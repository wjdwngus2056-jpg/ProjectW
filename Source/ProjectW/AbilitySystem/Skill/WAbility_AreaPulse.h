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

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="0"))
	float Damage = 35;

	/** 범위에 실제로 포함된 오브젝트·바닥 타일에 전달하는 환경 진압량이다. */
	UPROPERTY(EditDefaultsOnly, Category = "Area", meta = (ClampMin = "0.0"))
	float SuppressionPower = 60;

	/** 범위 안의 실제 명중 대상마다 한 번 판정하는 화염 속성의 추가 발화 확률이다. */
	UPROPERTY(EditDefaultsOnly, Category = "Area|Fire", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AdditionalIgnitionProbability = 0;

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="1"))
	float Radius = 200;

	UPROPERTY(EditDefaultsOnly, Category="Area", meta=(ClampMin="1"))
	float MaxRange = 850;
};
