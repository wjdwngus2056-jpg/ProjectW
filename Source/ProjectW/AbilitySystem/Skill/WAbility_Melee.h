// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeEffect.h"
#include "WAbility_Melee.generated.h"

class UWStatusCharacterMovement;
class UWStatusEffectComponent;

/** 단발/연타의 준비·고정 방향 근접 판정과 회복을 소유한다. AI와 입력은 공통 스킬 실행만 요청한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWAbility_Melee : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_Melee();
	virtual float GetAIUseRange() const override { return Reach; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void OnEnd(bool bCancelled) override;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="1"))
	float Damage = 20;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="1"))
	float Reach = 180;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="0.1"))
	float WindupSeconds = 0.8f;

	/** 공통 근접 판정의 데이터 변형: 격퇴타·횡격도 같은 커밋과 피아 검증을 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="1", ClampMax="180"))
	float HalfAngleDegrees = 60;

	UPROPERTY(EditDefaultsOnly, Category="Melee")
	bool bHitAll = false;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="0"))
	float KnockbackSpeed = 0;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(ClampMin="0"))
	float RecoverySeconds = 0;

	/** 기본값1은 기존 단발이다. 연타는 같은 실행/쿨다운으로 각 타격의 방향만 준비 때 새로 고정한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee|Combo", meta = (ClampMin = "1", ClampMax = "8"))
	int32 StrikeCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Melee|Combo", meta = (ClampMin = "0.1"))
	float StrikeInterval = 0.55f;

private:
	/** 지정 대상 없는 방향 공격은 타격 순간 부채꼴 안의 가장 가까운 적 한 명을 찾는다. */
	AActor* FindDirectionalTarget(const FWAbilityContext& Context) const;
	void Strike(FWAbilityContext Context);
	void FinishRecovery(uint64 ExecutionId);
	void PrepareComboStrike(uint64 ExecutionId, float PreparationSeconds);
	void CheckComboMovement(uint64 ExecutionId);
	void HandleComboStatus(FName PartId, FName StatusId, bool bActive);
	FWAbilityContext ComboContext;
	FWAttackFootprint ComboFootprint;
	FVector ComboLocation = FVector::ZeroVector;
	TWeakObjectPtr<UWStatusCharacterMovement> ComboMovement;
	TWeakObjectPtr<UWStatusEffectComponent> ComboStatus;
	int32 RemainingStrikes = 0;
	int32 ComboTelegraphId = 0;
	FWSkillTreeBenefits Training;
};
