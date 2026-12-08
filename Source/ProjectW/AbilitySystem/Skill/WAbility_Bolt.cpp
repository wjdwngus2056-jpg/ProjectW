// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WAbility_Bolt.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Projectile, "Skill.Type.Projectile");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Feature_Suppression, "Skill.Feature.Suppression");

UWAbility_Bolt::UWAbility_Bolt()
{
	AbilityId = TEXT("Bolt");
	AbilityTags.AddTag(TAG_WSkill_Type_Projectile);
	SupportedModifierFeatures.AddTag(TAG_WSkill_Feature_Suppression);
	BaseCooldownSeconds = 0.25f;
	ProjectileClass = AWBoltProjectile::StaticClass();
}

bool UWAbility_Bolt::CanActivateCustom(const FWAbilityContext& Context) const
{
	return ProjectileClass && !ProjectileClass->HasAnyClassFlags(CLASS_Abstract) &&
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
	UWorld* World = IsValid(Caster) ? Caster->GetWorld() : nullptr;
	if (!World || !ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	// 시전자 중심에서 시작해 근거리 벽을 건너뛰지 않도록 합니다.
	const FVector Origin = Caster->GetActorLocation();
	const FVector Direction = ResolveLaunchDirection(Context, Caster, Origin);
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
	Projectile->SetImpactCue(ImpactCue);
	// 발사 시점의 속성·진압량을 복사한다. 이후 장착/설정 변화가 비행 중 투사체를 바꾸지 않는다.
	const float FinalSuppression = SuppressionPower + GetExecutionSuppressionBonus();
	Projectile->SetEnvironmentalImpact(AbilityTags, FinalSuppression,
		WFirePropagation::MakeSkillIgnitionChance(Caster, AdditionalIgnitionProbability));
	Projectile->FinishSpawning(SpawnTransform);
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt suppression snapshot Base=%.0f Bonus=%.0f Final=%.0f"),
		SuppressionPower, GetExecutionSuppressionBonus(), FinalSuppression);
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt fired execution=%llu projectile=%s direction=%s"),
		Context.ExecutionId, *GetNameSafe(Projectile), *Direction.ToString());
	EndAbility(Context.ExecutionId);
}
