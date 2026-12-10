// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_FirstAid.h"
#include "GameFramework/Actor.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Healing, "Skill.Type.Healing");

UWAbility_FirstAid::UWAbility_FirstAid()
{
	AbilityId = TEXT("PrototypeFirstAid");
	AbilityTags.AddTag(TAG_WSkill_Type_Healing);
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 8;
}

float UWAbility_FirstAid::GetHealingAmount() const
{
	const AActor* Owner = GetAbilityOwner();
	const auto* Learned = Owner ? Owner->FindComponentByClass<UWLearnedSkillsComponent>() : nullptr;
	// 영구 패시브는 기존 진행도 소유자에서 읽고 미션 강화석은 이번 실행의 복사본만 합성한다.
	return GetExecutionStat(EWAbilityStat::Healing, HealingAmount + (Learned ? Learned->GetFirstAidBonus() : 0));
}

bool UWAbility_FirstAid::CanActivateCustom(const FWAbilityContext& Context) const
{
	const AActor* Owner = GetAbilityOwner();
	const auto* Health = Owner ? Owner->FindComponentByClass<UWHealthComponent>() : nullptr;
	return Health && Health->CanReceiveHealing() && FMath::IsFinite(GetHealingAmount()) && GetHealingAmount() > 0;
}

void UWAbility_FirstAid::OnActivate(const FWAbilityContext& Context)
{
	// 이번 실행 값을 먼저 복사한다. 패시브 변경이 이미 커밋한 결과를 소급 변경하지 않는다.
	const float Amount = GetHealingAmount();
	if (!CommitAbility(Context.ExecutionId))
		return;
	if (auto* Health = GetAbilityOwner()->FindComponentByClass<UWHealthComponent>())
		Health->TryRestoreHealth(Amount);
	EndAbility(Context.ExecutionId);
}
