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

void UWAbility_Bolt::OnActivate(const FWAbilityContext& Context)
{
	// 지연/연사 중 선택이 바뀌어도 이 실행은 시작 시점의 설정을 유지한다.
	ExecutionHoming = Homing;
	AActor* Caster = GetAbilityOwner();
	const FVector Origin = Caster->GetActorLocation();
	const FVector Direction = ResolveLaunchDirection(Context, Caster, Origin);
	RemainingShots = FMath::RandRange(MinBurstCount, MaxBurstCount);
	FWAttackTelegraph Preview;
	Preview.Footprint.Shape = EWAttackShape::SweptSphere;
	Preview.Footprint.Origin = Origin;
	Preview.Footprint.Rotation = Direction.Rotation();
	const auto* Definition = ProjectileClass->GetDefaultObject<AWBoltProjectile>();
	const float LifetimeRange = Definition->GetDefaultTravelDistance();
	const float PreviewRangeLimit = MaxRange > 0 ? (LifetimeRange > 0 ? FMath::Min(MaxRange, LifetimeRange) : MaxRange) : LifetimeRange;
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

	// 예고와 실제 탄이 같은 고정 방향을 사용한다. 대상 추적이나 명중 보정은 하지 않는다.
	WindupPresentation.Start(Caster, WindupCue, Origin, Origin + Direction * Preview.Footprint.Extent.X);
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

	Projectile->SetDamage(Damage);
	Projectile->SetMaxTravelDistance(MaxRange);
	Projectile->SetImpactCue(ImpactCue);
	Projectile->SetHomingTarget(FindHomingTarget(Context, Origin, Direction), ExecutionHoming.Acceleration);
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
	if (GetState() != EWAbilityState::Idle || !Definition.Homing.IsValid())
		return false;
	Homing = Definition.Homing;
	return true;
}

bool UWAbility_Bolt::SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const
{
	return Definition.Homing.IsValid();
}

AActor* UWAbility_Bolt::FindHomingTarget(const FWAbilityContext& Context, const FVector& Origin, const FVector& Direction) const
{
	if (!ExecutionHoming.bEnabled)
		return nullptr;
	AActor* Caster = GetAbilityOwner();
	const double MinimumDot = FMath::Cos(FMath::DegreesToRadians(ExecutionHoming.HalfAngleDegrees));
	auto Eligible = [&](AActor* Target)
	{
		if (!WCombatQueries::IsLivingHostile(Caster, Target) || !Target->GetRootComponent())
			return false;
		const FVector Offset = Target->GetActorLocation() - Origin;
		return Offset.SizeSquared() <= FMath::Square(ExecutionHoming.AcquisitionRange) &&
			FVector::DotProduct(Direction, Offset.GetSafeNormal()) >= MinimumDot &&
			WCombatQueries::HasClearSkillPath(Caster, Target->GetActorLocation(), Target);
	};
	// AI의 명시 대상도 같은 거리·전방·시야 조건을 통과해야 한다.
	if (Eligible(Context.TargetActor.Get()))
		return Context.TargetActor.Get();
	AActor* Best = nullptr;
	double BestScore = -2;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (!Eligible(*It))
			continue;
		const FVector Offset = It->GetActorLocation() - Origin;
		const double Score = FVector::DotProduct(Direction, Offset.GetSafeNormal()) - Offset.Size() * 0.00001;
		if (Score > BestScore)
		{
			Best = *It;
			BestScore = Score;
		}
	}
	// 대상 없음은 원래 조준·발사 방향을 바꾸지 않는 직진 경로다.
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt homing acquired=%s"), *GetNameSafe(Best));
	return Best;
}
