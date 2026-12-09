// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_AllySupport.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Support, "Skill.Type.Support");

UWAbility_AllySupport::UWAbility_AllySupport()
{
	AbilityId = TEXT("AllyAid");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 8;
	AbilityTags.AddTag(TAG_WSkill_Type_Support);
}

UWAbility_AllyGuard::UWAbility_AllyGuard()
{
	AbilityId = TEXT("AllyGuard");
	bProtect = true;
	BaseCooldownSeconds = 10;
}

AActor* UWAbility_AllySupport::FindRecipient() const
{
	const AActor* Owner = GetAbilityOwner();
	const auto* Team = Owner ? Owner->FindComponentByClass<UWCombatTeamComponent>() : nullptr;
	if (!Team || !GetWorld())
		return nullptr;
	AActor* Closest = nullptr;
	double BestDistance = FMath::Square(Range);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const auto* OtherTeam = It->FindComponentByClass<UWCombatTeamComponent>();
		const auto* Health = It->FindComponentByClass<UWHealthComponent>();
		if (*It == Owner || !OtherTeam || OtherTeam->TeamId != Team->TeamId || !Health || !Health->CanReceiveSupport() ||
			UWCombatTeamComponent::AreHostile(Owner, *It) || (!bProtect && !Health->CanReceiveHealing()))
			continue;
		const double Distance = FVector::DistSquared(Owner->GetActorLocation(), It->GetActorLocation());
		if (Distance <= BestDistance && WCombatQueries::HasClearPath(Owner, It->GetActorLocation(), *It))
		{
			Closest = *It;
			BestDistance = Distance;
		}
	}
	return Closest;
}

bool UWAbility_AllySupport::CanActivateCustom(const FWAbilityContext& Context) const
{
	return FMath::IsFinite(Range) && Range > 0 && FMath::IsFinite(HealingAmount) && HealingAmount > 0 &&
		FMath::IsFinite(DamageReduction) && DamageReduction > 0 && DamageReduction <= 0.9f &&
		FMath::IsFinite(ProtectionSeconds) && ProtectionSeconds > 0 && ProtectionSeconds <= 60 && FindRecipient();
}

void UWAbility_AllySupport::OnActivate(const FWAbilityContext& Context)
{
	// 커밋도 선택 조건을 재검증한다. 정식 동료 편성이나 플레이어 Controller에 의존하지 않는다.
	AActor* Target = FindRecipient();
	if (!Target || !CommitAbility(Context.ExecutionId))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}
	auto* Health = Target->FindComponentByClass<UWHealthComponent>();
	const bool bApplied = bProtect ? Health->TryApplyProtection(DamageReduction, ProtectionSeconds) : Health->TryRestoreHealth(HealingAmount);
	if (bApplied)
		DrawDebugSphere(GetWorld(), Target->GetActorLocation(), 65, 16, bProtect ? FColor::Blue : FColor::Green, false, 0.6f);
	EndAbility(Context.ExecutionId);
}
