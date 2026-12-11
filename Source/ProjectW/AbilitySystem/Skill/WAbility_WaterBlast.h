// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeEffect.h"
#include "WAbility_WaterBlast.generated.h"

/** 조준을 따라가는 물줄기의 첫 충돌 지점에 접촉 시간만큼 피해와 진압을 적용한다. */
UCLASS()
class PROJECTW_API UWAbility_WaterBlast : public UWAbility
{
	GENERATED_BODY()

public:
	virtual TArray<EWAbilityStat> GetSupportedStats() const override { return { EWAbilityStat::CooldownSeconds, EWAbilityStat::Suppression, EWAbilityStat::Damage, EWAbilityStat::Range }; }
	UWAbility_WaterBlast();
	virtual bool SupportsHitEffects() const override { return true; }
	virtual float GetAIUseRange() const override { return MaxRange; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void OnInputReleased(uint64 ExecutionId) override;
	virtual void OnEnd(bool bCancelled) override;

private:
	void UpdateChannel(uint64 ExecutionId, bool bReleased);
	void ApplyContact(uint64 ExecutionId, const FHitResult& Hit, const FVector& Direction, float Seconds);

	UPROPERTY(EditDefaultsOnly, Category = "Water Blast", meta = (ClampMin = "1.0"))
	float MaxRange = 900.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Water Blast", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Water Blast", meta = (ClampMin = "0.0"))
	float SuppressionPerSecond = 60.0f;

	/** 접촉 시간을 모아 이 주기마다 효과를 적용한다. 빔 조준 갱신 주기와는 독립적이다. */
	UPROPERTY(EditDefaultsOnly, Category = "Water Blast", meta = (ClampMin = "0.01"))
	float EffectInterval = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Water Blast|Presentation", meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle ChannelCue;

	FWAbilityBeamCue BeamCue;
	TWeakObjectPtr<AActor> LastContact;
	double LastSampleTime = 0.0;
	double StopTime = 0.0;
	double ContactSeconds = 0.0;
	bool bCueStarted = false;
	FWSkillTreeBenefits Training;
	TWeakObjectPtr<class UWFireStateComponent> FocusedFire;
	float FocusSeconds = 0;
	// 같은 건물 안에서도 다른 피격 부위에 이전 접촉 시간을 넘기지 않는다.
	TWeakObjectPtr<class UPrimitiveComponent> UpgradeContact;
	TMap<FName, float> UpgradeContactSeconds;
};
