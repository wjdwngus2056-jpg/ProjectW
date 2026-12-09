// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_Scout.generated.h"

/** 주변 생존 적의 현재 위치만 잠시 표시한다. 비공개 엘리트·인벤토리 정보는 조회하지 않는다. */
UCLASS()
class PROJECTW_API UWAbility_Scout : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_Scout();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;

	UPROPERTY(EditDefaultsOnly, Category="Scout", meta=(ClampMin="1"))
	float Radius = 1200;

	UPROPERTY(EditDefaultsOnly, Category="Scout", meta=(ClampMin="0.1", ClampMax="60"))
	float Duration = 5;

private:
	void MarkThreats(uint64 ExecutionId);
	double EndsAt = 0;
};
