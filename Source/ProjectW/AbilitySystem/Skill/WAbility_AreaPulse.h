// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_AreaPulse.generated.h"

/** 고정 우클릭: 조준 위치의 작은 범위 공격. 위치·피아·벽 검증은 입력과 독립적이다. */
UCLASS(Blueprintable)
class PROJECTW_API UWAbility_AreaPulse : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_AreaPulse();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="1"))
	float Damage = 35;

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="1"))
	float Radius = 200;

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="1"))
	float MaxRange = 850;
};
