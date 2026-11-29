// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_AreaPulse.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Area, "Skill.Type.Area");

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
	return IsValid(Owner) && Context.bHasAimLocation && !Context.AimLocation.ContainsNaN() &&
		FMath::IsFinite(Damage) && Damage > 0 && FMath::IsFinite(Radius) && Radius > 0 &&
		FMath::IsFinite(MaxRange) && MaxRange > 0 &&
		FMath::Abs(Context.AimLocation.Z - Owner->GetActorLocation().Z) <= 100 &&
		FVector::DistSquared(Owner->GetActorLocation(), Context.AimLocation) <= FMath::Square(MaxRange) &&
		WCombatQueries::HasClearPath(Owner, Context.AimLocation, Context.TargetActor.Get());
}

void UWAbility_AreaPulse::OnActivate(const FWAbilityContext& Context)
{
	if (!CommitAbility(Context.ExecutionId))
		return;

	AActor* Owner = GetAbilityOwner();
	const auto* Pawn = Cast<APawn>(Owner);
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllDynamicObjects);
	GetWorld()->OverlapMultiByObjectType(Hits, Context.AimLocation, FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(WAreaPulse), false, Owner));
	TSet<AActor*> Applied;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		// 복수 컴포넌트 중복과 중심에서 벽 너머로 퍼지는 피해를 각각 차단한다.
		if (Applied.Contains(Target) || !WCombatQueries::IsLivingHostile(Owner, Target))
			continue;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(WAreaImpact), false, Owner);
		FHitResult Block;

		if (GetWorld()->LineTraceSingleByChannel(Block, Context.AimLocation, Target->GetActorLocation(), ECC_Visibility, Params) && Block.GetActor() != Target)
			continue;

		Applied.Add(Target);
		UGameplayStatics::ApplyDamage(Target, Damage, Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
	}
	// 테스트용 범위 표시이며 정식 효과는 동일 판정 중심·반경을 사용한다.
	DrawDebugSphere(GetWorld(), Context.AimLocation, Radius, 24, FColor::Cyan, false, 0.4f, 0, 2);
	EndAbility(Context.ExecutionId);
}
