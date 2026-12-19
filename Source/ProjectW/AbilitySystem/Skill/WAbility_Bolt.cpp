// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WAbility_Bolt.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "TimerManager.h"
#include "EngineUtils.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Projectile, "Skill.Type.Projectile");

UWAbility_Bolt::UWAbility_Bolt()
{
	AbilityId = TEXT("Bolt");
	AbilityTags.AddTag(TAG_WSkill_Type_Projectile);
	SupportedModifierFeatures.AddTag(WSkillFeatureTags::Suppression);
	BaseCooldownSeconds = 0.25f;
	ProjectileClass = AWBoltProjectile::StaticClass();
}

bool UWAbility_Bolt::CanActivateCustom(const FWAbilityContext& Context) const
{
	if (!Homing.IsValid())
		return false;
	if (!ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract) ||
		!FMath::IsFinite(MaxRange) || MaxRange < 0.0f || !FMath::IsFinite(WindupSeconds) || WindupSeconds < 0.0f)
	{
		return false;
	}
	if (MinBurstCount < 1 || MaxBurstCount < MinBurstCount || MaxBurstCount > 32 ||
		!FMath::IsFinite(BurstInterval) || BurstInterval < 0.05f)
	{
		return false;
	}

	// 커서는 환경 표면도 겨냥한다. 명시적으로 대상을 선택한 요청만 적대·사거리·발사 경로를 검사한다.
	if (!Context.bHasAimLocation && !Context.TargetActor.IsExplicitlyNull())
	{
		AActor* Caster = GetAbilityOwner();
		const AActor* Target = Context.TargetActor.Get();
		if (!WCombatQueries::IsLivingHostile(Caster, Target) ||
			(MaxRange > 0.0f && Caster->GetDistanceTo(Target) > MaxRange) ||
			!WCombatQueries::HasClearSkillPath(Caster, Target->GetTargetLocation(Caster), Target))
		{
			return false;
		}
	}

	return
		FMath::IsFinite(Damage) && Damage >= 0.0f && FMath::IsFinite(SuppressionPower) && SuppressionPower >= 0 &&
		FMath::IsFinite(AdditionalIgnitionProbability) && AdditionalIgnitionProbability >= 0 && AdditionalIgnitionProbability <= 1;
}

FVector UWAbility_Bolt::ResolveLaunchDirection(const FWAbilityContext& Context, AActor* Caster, const FVector& Origin) const
{
	FVector Offset = FVector::ZeroVector;
	if (Context.bHasAimLocation)
	{
		Offset = Context.AimLocation - Origin;
		const double Radius = ProjectileClass->GetDefaultObject<AWBoltProjectile>()->GetCollisionRadius();

		// 구의 표면이 조준점에 닿도록 중심 경로를 띄운다. 표면 뒤나 반경 안에서는 원래 지점을 향한다.
		if (FVector::DotProduct(-Offset, Context.AimSurfaceNormal) > Radius)
		{
			Offset += Context.AimSurfaceNormal * Radius;
		}
	}
	else if (const AActor* Target = Context.TargetActor.Get())
	{
		// AI가 선택한 대상의 현재 높이도 포함한다. 발사 뒤에는 경로가 고정된다.
		Offset = Target->GetTargetLocation(Caster) - Origin;
	}

	if (!Offset.ContainsNaN() && !Offset.IsNearlyZero())
	{
		return Offset.GetSafeNormal();
	}

	return Context.AimDirection;
}

FVector UWAbility_Bolt::ResolveHomingForward(const FWAbilityContext& Context) const
{
	const FVector Forward = Context.AimDirection.GetSafeNormal2D();
	// 정상 요청은 커서 조준 방향을 사용한다. 수평 성분이 없는 요청만 소유자의 정면으로 대체한다.
	return !Forward.ContainsNaN() && !Forward.IsNearlyZero() ? Forward : GetAbilityOwner()->GetActorForwardVector().GetSafeNormal2D();
}

void UWAbility_Bolt::OnActivate(const FWAbilityContext& Context)
{
	// 지연/연사 중 선택이 바뀌어도 이 실행은 시작 시점의 설정을 유지한다.
	ExecutionHoming = Homing;
	const float BaseRange = MaxRange > 0 ? MaxRange : ProjectileClass->GetDefaultObject<AWBoltProjectile>()->GetDefaultTravelDistance();
	ExecutionRange = GetExecutionStat(EWAbilityStat::Range, BaseRange);
	AActor* Caster = GetAbilityOwner();
	const FVector Origin = Caster->GetActorLocation();
	const FVector Direction = ResolveLaunchDirection(Context, Caster, Origin);
	RemainingShots = FMath::RandRange(MinBurstCount, MaxBurstCount);
	FWAttackTelegraph Preview;
	Preview.Footprint.Shape = EWAttackShape::SweptSphere;
	Preview.Footprint.Origin = Origin;
	const FVector HomingForward = ResolveHomingForward(Context);
	const FVector PreviewDirection = FindHomingTarget(Origin, HomingForward) ? HomingForward : Direction;
	Preview.Footprint.Rotation = PreviewDirection.Rotation();
	const auto* Definition = ProjectileClass->GetDefaultObject<AWBoltProjectile>();
	const float LifetimeRange = Definition->GetDefaultTravelDistance();
	const float PreviewRangeLimit = ExecutionRange > 0 ? ExecutionRange : LifetimeRange;
	Preview.Footprint.Extent = FVector(PreviewRangeLimit, Definition->GetCollisionRadius(), 0);
	Preview.ActivatesAt = GetWorld()->GetTimeSeconds() + WindupSeconds;
	Preview.EndsAt = Preview.ActivatesAt + (RemainingShots - 1) * BurstInterval;
	Preview.RepeatCount = RemainingShots;
	Preview.RepeatInterval = BurstInterval;
	TelegraphId = BeginAttackTelegraph(Preview);
	if (GetActiveExecutionId() != Context.ExecutionId || GetState() != EWAbilityState::Preparing)
	{
		return;
	}
	if (WindupSeconds <= 0.0f)
	{
		Launch(Context, Origin, Direction);
		return;
	}

	// 기본형의 준비 방향은 고정한다. 유도형만 발사 때 현재 유효한 전방 목표를 재검사한다.
	WindupPresentation.Start(Caster, WindupCue, Origin, Origin + PreviewDirection * Preview.Footprint.Extent.X);
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer,
		FTimerDelegate::CreateUObject(this, &ThisClass::Launch, Context, Origin, Direction), WindupSeconds, false);
}

void UWAbility_Bolt::Launch(FWAbilityContext Context, FVector Origin, FVector Direction)
{
	// 공통 종료가 타이머를 제거하지만 오래된 실행의 콜백도 새 실행을 발사하지 못하게 한다.
	if (Context.ExecutionId != GetActiveExecutionId() ||
		(GetState() != EWAbilityState::Preparing && GetState() != EWAbilityState::Committed))
	{
		return;
	}

	AActor* Caster = GetAbilityOwner();
	UWorld* World = IsValid(Caster) ? Caster->GetWorld() : nullptr;
	if (!World || !CanActivateCustom(Context))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	// 시전자 중심에서 시작해 근거리 벽을 건너뛰지 않도록 합니다.
	// 예고 시작점도 고정해 준비 중 시전자가 밀려나도 표시와 실제 발사 원점이 달라지지 않는다.
	const FVector HomingForward = ResolveHomingForward(Context);
	AActor* HomingTarget = FindHomingTarget(Origin, HomingForward);
	// 목표를 직접 겨냥하지 않는다. 수평 정면 초기 속도 뒤 엔진 유도가 실제 곡선을 만든다.
	// 유효 목표가 없으면 바닥·화점을 겨냥한 원래 방향을 그대로 사용한다.
	if (HomingTarget)
		Direction = HomingForward;
	const FTransform SpawnTransform(Direction.Rotation(), Origin);
	AWBoltProjectile* Projectile = World->SpawnActorDeferred<AWBoltProjectile>(
		ProjectileClass, SpawnTransform, Caster, Cast<APawn>(Caster),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Projectile))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	// 생성 준비가 끝난 후 커밋하고, 성공한 실행만 월드에서 발사합니다.
	if (!CommitAbility(Context.ExecutionId))
	{
		Projectile->Destroy();
		return;
	}
	ActivateAttackTelegraph(TelegraphId);
	if (!IsCommittedExecution(Context.ExecutionId))
	{
		Projectile->Destroy();
		return;
	}

	Projectile->SetDamage(GetExecutionStat(EWAbilityStat::Damage, Damage));
	Projectile->SetHitEffects(GetExecutionHitEffects());
	Projectile->SetMaxTravelDistance(ExecutionRange);
	// 사거리 강화는 예고만 늘리지 않고 실제 비행 수명도 같은 비율로 늘린다.
	const float NaturalRange = ProjectileClass->GetDefaultObject<AWBoltProjectile>()->GetDefaultTravelDistance();
	if (NaturalRange > 0 && ExecutionRange > NaturalRange)
		Projectile->SetExtendedTravelRange(ExecutionRange / NaturalRange);
	Projectile->SetImpactCue(GetExecutionImpactCue(ImpactCue));
	Projectile->SetHomingTarget(HomingTarget, ExecutionHoming.Acceleration);
	// 발사 시점의 속성·진압량을 복사한다. 이후 장착/설정 변화가 비행 중 투사체를 바꾸지 않는다.
	const float FinalSuppression = GetExecutionStat(EWAbilityStat::Suppression, SuppressionPower);
	Projectile->SetEnvironmentalImpact(AbilityTags, FinalSuppression,
		WFirePropagation::MakeSkillIgnitionChance(Caster, AdditionalIgnitionProbability));
	Projectile->FinishSpawning(SpawnTransform);
	WindupPresentation.Stop();
	WAbilityCue::PlayBurst(Caster, LaunchCue, Origin, Direction.Rotation());
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt suppression snapshot Base=%.0f Bonus=%.0f Final=%.0f"),
		SuppressionPower, FinalSuppression - SuppressionPower, FinalSuppression);
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt fired execution=%llu projectile=%s direction=%s"),
		Context.ExecutionId, *GetNameSafe(Projectile), *Direction.ToString());
	if (--RemainingShots <= 0)
	{
		EndAbility(Context.ExecutionId);
	}
	else
	{
		// 다음 발사도 객체 delegate와 같은 실행 ID로 예약하므로 사망·교체·미션 종료가 모두 닫는다.
		FTimerHandle Timer;
		World->GetTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &ThisClass::Launch, Context, Origin, Direction), BurstInterval, false);
	}
}

void UWAbility_Bolt::OnEnd(bool bCancelled)
{
	// 타이머는 공통 부모가 정리한다. 예고는 발사·장착 교체·사망·미션 종료에서 동일하게 닫는다.
	WindupPresentation.Stop();
	RemainingShots = 0;
	TelegraphId = 0;
}

bool UWAbility_Bolt::ConfigureMissionVariant(const FWSpellVariantDefinition& Definition)
{
	if (!Definition.Homing.IsValid() || !Super::ConfigureMissionVariant(Definition))
		return false;
	Homing = Definition.Homing;
	return true;
}

bool UWAbility_Bolt::SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const
{
	return Definition.Homing.IsValid() && !Definition.Area.bEnabled;
}

AActor* UWAbility_Bolt::FindHomingTarget(const FVector& Origin, const FVector& Forward) const
{
	if (!ExecutionHoming.bEnabled || Forward.IsNearlyZero())
		return nullptr;
	AActor* Caster = GetAbilityOwner();
	const double MinimumDot = FMath::Cos(FMath::DegreesToRadians(ExecutionHoming.HalfAngleDegrees));
	float Range = ExecutionHoming.AcquisitionRange;
	// 탐색 범위가 스킬 사거리나 현재 투사체 속도·수명으로 도달할 거리보다 넓어지지 않게 한다.
	if (ExecutionRange > 0)
		Range = FMath::Min(Range, ExecutionRange);
	const float TravelRange = ExecutionRange;
	if (TravelRange > 0)
		Range = FMath::Min(Range, TravelRange);
	AActor* Best = nullptr;
	double BestDistanceSquared = FMath::Square(static_cast<double>(Range));
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (!WCombatQueries::IsLivingHostile(Caster, *It) || !It->GetRootComponent())
			continue;
		const FVector Offset = It->GetActorLocation() - Origin;
		const double DistanceSquared = Offset.SizeSquared();
		// 수평 전방 판정과 실제 거리를 분리한다. 바닥 조준의 높이나 몸 회전 지연은 선택에 쓰지 않는다.
		if (DistanceSquared > BestDistanceSquared || Offset.SizeSquared2D() <= FMath::Square(UE_KINDA_SMALL_NUMBER) ||
			FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) < MinimumDot ||
			!WCombatQueries::HasClearSkillPath(Caster, It->GetActorLocation(), *It))
			continue;
		// 같은 거리만 안정적인 경로 이름으로 정렬한다. 각도나 명시 대상이 더 가까운 적을 밀어내지 않는다.
		if (!Best || DistanceSquared < BestDistanceSquared || It->GetPathName() < Best->GetPathName())
		{
			Best = *It;
			BestDistanceSquared = DistanceSquared;
		}
	}
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt homing nearest=%s range=%.0f distance=%.0f"),
		*GetNameSafe(Best), Range, Best ? FMath::Sqrt(BestDistanceSquared) : 0.0);
	return Best;
}
