// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeEffect.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"

bool UWLearnAbilityEffect::Validate(FString& Error) const
{
	const UWAbility* Definition = AbilityClass.GetDefaultObject();
	if (!Definition || AbilityClass->HasAnyClassFlags(CLASS_Abstract) || !Definition->IsDefinitionValid())
	{
		Error = TEXT("실행 가능한 Ability 클래스·ID·슬롯·쿨다운이 필요합니다.");
		return false;
	}
	return true;
}

void UWLearnAbilityEffect::Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const
{
	Benefits.AbilitiesByNode.Add(NodeId, AbilityClass);
}

bool UWFirstAidBonusEffect::Validate(FString& Error) const
{
	if (!FMath::IsFinite(HealingBonus) || HealingBonus < 0 || HealingBonus > 1000000)
	{
		Error = TEXT("응급처치 추가 회복량은 유한한 0~1000000 값이어야 합니다.");
		return false;
	}
	return true;
}

void UWFirstAidBonusEffect::Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const
{
	Benefits.FirstAidBonus += HealingBonus;
}

bool UWMissionCurrencyBonusEffect::Validate(FString& Error) const
{
	if (BonusBasisPoints < 0 || BonusBasisPoints > 10000)
	{
		Error = TEXT("성공 재화 가산값은 0~10000bp여야 합니다.");
		return false;
	}
	return true;
}

void UWMissionCurrencyBonusEffect::Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const
{
	Benefits.CurrencyBonusBasisPoints += BonusBasisPoints;
}
