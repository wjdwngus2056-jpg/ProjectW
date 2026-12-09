// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_AreaPulse.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Area, "Skill.Type.Area");

namespace
{
	FVector GetAreaCenter(const FWAbilityContext& Context)
	{
		// 범위 스킬의 시야 검사 시작점이 표면 내부로 들어가지 않게 띄운다.
		constexpr double SurfaceClearance = 3.0;
		return Context.AimLocation + Context.AimSurfaceNormal * SurfaceClearance;
	}
}

UWAbility_AreaPulse::UWAbility_AreaPulse()
{
	AbilityId = TEXT("PrototypeAreaPulse");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	AbilityTags.AddTag(TAG_WSkill_Type_Area);
	BaseCooldownSeconds = 3;
}

bool UWAbility_AreaPulse::CanActivateCustom(const FWAbilityContext& Context) const
{
	const AActor* Owner = GetAbilityOwner();
	const FVector Center = GetAreaCenter(Context);
	return IsValid(Owner) && Context.bHasAimLocation && !Context.AimLocation.ContainsNaN() &&
		// 적 피해가 없는 환경 전용 변형도 같은 명중 경로를 사용할 수 있다.
		FMath::IsFinite(Damage) && Damage >= 0 && FMath::IsFinite(Radius) && Radius > 0 &&
		FMath::IsFinite(SuppressionPower) && SuppressionPower >= 0 &&
		FMath::IsFinite(AdditionalIgnitionProbability) && AdditionalIgnitionProbability >= 0 && AdditionalIgnitionProbability <= 1 &&
		FMath::IsFinite(MaxRange) && MaxRange > 0 &&
		FMath::Abs(Center.Z - Owner->GetActorLocation().Z) <= 100 &&
		FVector::DistSquared(Owner->GetActorLocation(), Center) <= FMath::Square(MaxRange) &&
		WCombatQueries::HasClearPath(Owner, Center, Context.TargetActor.Get());
}

void UWAbility_AreaPulse::OnActivate(const FWAbilityContext& Context)
{
	if (!CommitAbility(Context.ExecutionId))
		return;

	AActor* Owner = GetAbilityOwner();
	const auto* Pawn = Cast<APawn>(Owner);
	const FVector Center = GetAreaCenter(Context);
	const FWFireIgnitionChance IgnitionChance = WFirePropagation::MakeSkillIgnitionChance(Owner, AdditionalIgnitionProbability);
	const auto Benefits = UWLearnedSkillsComponent::ReadBenefits(Owner);
	TArray<FOverlapResult> Hits;
	// 바닥 타일의 WorldStatic도 포함한다. 대상의 종류보다 실제 범위와 명중 시야를 기준으로 적용한다.
	FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllObjects);
	GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(WAreaPulse), false, Owner));
	TSet<AActor*> DamagedActors;
	TSet<UWFireStateComponent*> AppliedSurfaces;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		// 복수 컴포넌트 중복과 중심에서 벽 너머로 퍼지는 피해를 각각 차단한다.
		auto* Fire = IsValid(Target) ? UWFireStateComponent::FindForSurface(Hit.GetComponent()) : nullptr;
		const bool bHostile = WCombatQueries::IsLivingHostile(Owner, Target);
		if (!IsValid(Target) || (!bHostile && !Fire))
			continue;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(WAreaImpact), false, Owner);
		FHitResult Block;

		const FVector End = Fire ? (Fire->HasExplicitSurface() ? Fire->GetSurfaceBounds().GetClosestPointTo(Center) :
			WFirePropagation::GetSurfacePoint(Target)) : Target->GetActorLocation();
		if (GetWorld()->LineTraceSingleByChannel(Block, Center, End, ECC_Visibility, Params) &&
			(Fire && Fire->HasExplicitSurface() ? Block.GetComponent() != Hit.GetComponent() : Block.GetActor() != Target))
			continue;

		// 환경은 부위별 한 번, 전투 피해는 Actor별 한 번으로 각각 중복을 제거한다.
		if (Fire && !AppliedSurfaces.Contains(Fire))
		{
			AppliedSurfaces.Add(Fire);
			Fire->TryApplySkillSuppression(AbilityTags, SuppressionPower, Benefits.WetGroundSeconds);
			Fire->TryApplySkillIgnition(AbilityTags, IgnitionChance);
		}

		if (bHostile && !DamagedActors.Contains(Target))
		{
			DamagedActors.Add(Target);
			UGameplayStatics::ApplyDamage(Target, Damage, Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
		}
	}
	// 테스트용 범위 표시이며 정식 효과는 동일 판정 중심·반경을 사용한다.
	DrawDebugSphere(GetWorld(), Center, Radius, 24, FColor::Cyan, false, 0.4f, 0, 2);
	EndAbility(Context.ExecutionId);
}
