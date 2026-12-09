// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_AllySupport.generated.h"

/** 플레이어·AI 공용 지원술. 같은 팀 생존자 중 거리·시야를 만족하는 한 명만 선택한다. */
UCLASS()
class PROJECTW_API UWAbility_AllySupport : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_AllySupport();
	virtual float GetAIUseRange() const override { return Range; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;

	UPROPERTY(EditDefaultsOnly, Category="Support", meta=(ClampMin="1"))
	float Range = 600;

	UPROPERTY(EditDefaultsOnly, Category="Support", meta=(ClampMin="1"))
	float HealingAmount = 25;

	UPROPERTY(EditDefaultsOnly, Category="Support")
	bool bProtect = false;

	UPROPERTY(EditDefaultsOnly, Category="Support", meta=(ClampMin="0.01", ClampMax="0.9"))
	float DamageReduction = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category="Support", meta=(ClampMin="0.1", ClampMax="60"))
	float ProtectionSeconds = 5;

private:
	AActor* FindRecipient() const;
};

/** 보호 변형도 같은 수신자 선택·커밋·종료 경로를 사용한다. */
UCLASS()
class PROJECTW_API UWAbility_AllyGuard : public UWAbility_AllySupport
{
	GENERATED_BODY()

public:
	UWAbility_AllyGuard();
};
