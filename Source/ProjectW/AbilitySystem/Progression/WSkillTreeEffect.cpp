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

bool UWTrainingBonusEffect::Validate(FString& Error) const
{
	if (static_cast<uint8>(Benefit) > static_cast<uint8>(EWTrainingBenefit::MeleeCombo) ||
		!FMath::IsFinite(Magnitude) || Magnitude <= 0 || Magnitude > 10 ||
		!FMath::IsFinite(LimitOrSeconds) || LimitOrSeconds < 0 || LimitOrSeconds > 60 ||
		(Benefit == EWTrainingBenefit::MeleeRecovery && Magnitude > 0.9f) ||
		((Benefit == EWTrainingBenefit::WaterFocus || Benefit == EWTrainingBenefit::RescueSpeed ||
		Benefit == EWTrainingBenefit::MeleeCombo) && LimitOrSeconds <= 0))
	{
		Error = TEXT("패시브 종류·양수 크기·상한 또는 유지 시간을 확인하세요.");
		return false;
	}
	return true;
}

void UWTrainingBonusEffect::Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const
{
	// 실행 종류를 선택하는 분기가 아니라 영구 수치 스냅샷의 합산이다.
	switch (Benefit)
	{
	case EWTrainingBenefit::WaterFocus:
		Benefits.FocusGainPerSecond += Magnitude;
		Benefits.FocusMaximumBonus += LimitOrSeconds;
		break;
	case EWTrainingBenefit::WetGround: Benefits.WetGroundSeconds += Magnitude; break;
	case EWTrainingBenefit::RescueSpeed:
		Benefits.RescueSpeedBonus += Magnitude;
		Benefits.RescueSpeedSeconds = FMath::Max(Benefits.RescueSpeedSeconds, LimitOrSeconds);
		break;
	case EWTrainingBenefit::MeleeRecovery: Benefits.RecoveryReduction = FMath::Min(0.9f, Benefits.RecoveryReduction + Magnitude); break;
	case EWTrainingBenefit::MeleeCombo:
		Benefits.ComboDamageBonus += Magnitude;
		Benefits.ComboWindowSeconds = FMath::Max(Benefits.ComboWindowSeconds, LimitOrSeconds);
		break;
	}
}
