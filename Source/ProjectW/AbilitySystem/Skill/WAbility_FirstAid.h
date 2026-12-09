// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_FirstAid.generated.h"

/** 테스트용 액티브 사례: 기존 특수 슬롯으로 자신을 회복한다. 정식 구조 술법 콘텐츠는 후속이다. */
UCLASS()
class PROJECTW_API UWAbility_FirstAid : public UWAbility
{
	GENERATED_BODY()

public:
	virtual TArray<EWAbilityStat> GetSupportedStats() const override { return { EWAbilityStat::CooldownSeconds, EWAbilityStat::Healing }; }
	UWAbility_FirstAid();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;

	UPROPERTY(EditDefaultsOnly, Category="FirstAid", meta=(ClampMin="0"))
	float HealingAmount = 25;

private:
	float GetHealingAmount() const;
};
