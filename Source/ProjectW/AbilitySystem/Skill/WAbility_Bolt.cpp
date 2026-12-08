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
	if (!ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract) ||
		!FMath::IsFinite(MaxRange) || MaxRange < 0.0f || !FMath::IsFinite(WindupSeconds) || WindupSeconds < 0.0f)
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
	AActor* Caster = GetAbilityOwner();
	const FVector Origin = Caster->GetActorLocation();
	const FVector Direction = ResolveLaunchDirection(Context, Caster, Origin);
	if (WindupSeconds <= 0.0f)
	{
		Launch(Context, Direction);
		return;
	}

	// 예고와 실제 탄이 같은 고정 방향을 사용한다. 대상 추적이나 명중 보정은 하지 않는다.
	float PreviewRange = MaxRange;
	if (PreviewRange <= 0.0f)
	{
		PreviewRange = 1000.0f;
	}
	WindupPresentation.Start(Caster, WindupCue, Origin, Origin + Direction * PreviewRange);
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer,
		FTimerDelegate::CreateUObject(this, &ThisClass::Launch, Context, Direction), WindupSeconds, false);
}

void UWAbility_Bolt::Launch(FWAbilityContext Context, FVector Direction)
{
	// 공통 종료가 타이머를 제거하지만 오래된 실행의 콜백도 새 실행을 발사하지 못하게 한다.
	if (Context.ExecutionId != GetActiveExecutionId() || GetState() != EWAbilityState::Preparing)
	{
		return;
	}

	AActor* Caster = GetAbilityOwner();
	UWorld* World = IsValid(Caster) ? Caster->GetWorld() : nullptr;
	if (!World || !ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	// 시전자 중심에서 시작해 근거리 벽을 건너뛰지 않도록 합니다.
	const FVector Origin = Caster->GetActorLocation();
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

	Projectile->SetDamage(Damage);
	Projectile->SetMaxTravelDistance(MaxRange);
	Projectile->SetImpactCue(ImpactCue);
	// 발사 시점의 속성·진압량을 복사한다. 이후 장착/설정 변화가 비행 중 투사체를 바꾸지 않는다.
	const float FinalSuppression = SuppressionPower + GetExecutionSuppressionBonus();
	Projectile->SetEnvironmentalImpact(AbilityTags, FinalSuppression,
		WFirePropagation::MakeSkillIgnitionChance(Caster, AdditionalIgnitionProbability));
	Projectile->FinishSpawning(SpawnTransform);
	WindupPresentation.Stop();
	WAbilityCue::PlayBurst(Caster, LaunchCue, Origin, Direction.Rotation());
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt suppression snapshot Base=%.0f Bonus=%.0f Final=%.0f"),
		SuppressionPower, GetExecutionSuppressionBonus(), FinalSuppression);
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt fired execution=%llu projectile=%s direction=%s"),
		Context.ExecutionId, *GetNameSafe(Projectile), *Direction.ToString());
	EndAbility(Context.ExecutionId);
}

void UWAbility_Bolt::OnEnd(bool bCancelled)
{
	// 타이머는 공통 부모가 정리한다. 예고는 발사·장착 교체·사망·미션 종료에서 동일하게 닫는다.
	WindupPresentation.Stop();
}
