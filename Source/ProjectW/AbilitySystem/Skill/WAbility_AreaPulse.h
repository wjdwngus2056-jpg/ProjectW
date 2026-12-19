// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAreaPulseSettings.h"
#include "WAbility_AreaPulse.generated.h"

/** 공통 조준 위치의 영역 공격. 미션 변주·강화도 같은 범위·피아·벽 판정을 사용한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWAbility_AreaPulse : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_AreaPulse();
	virtual TArray<EWAbilityStat> GetSupportedStats() const override;
	virtual bool ConfigureMissionVariant(const FWSpellVariantDefinition& Definition) override;
	virtual bool SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const override;
	virtual bool SupportsMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const override;

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void OnEnd(bool bCancelled) override;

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

private:
	void Advance(uint64 ExecutionId);
	void ApplyPulse(uint64 ExecutionId);
	void PullTargets(uint64 ExecutionId, float DeltaSeconds);
	bool HasImpactSight(const class UPrimitiveComponent* Surface, class UWStatusPart* Fire) const;

	FWAreaPulseSettings Pattern;
	FWAreaPulseSettings ExecutionPattern;
	FWAreaPulseUpgrade ExecutionUpgrade;
	FVector ExecutionCenter = FVector::ZeroVector;
	float ExecutionRadius = 0;
	float ExecutionDamage = 0;
	float ExecutionSuppression = 0;
	float ExecutionWetGroundSeconds = 0;
	double LastAdvanceAt = 0;
	double NextPulseAt = 0;
	int32 PulsesApplied = 0;
	TMap<TWeakObjectPtr<AActor>, int32> TargetHits;
};
