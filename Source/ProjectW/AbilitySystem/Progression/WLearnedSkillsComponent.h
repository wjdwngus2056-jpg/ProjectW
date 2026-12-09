// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WSkillTreeEffect.h"
#include "WLearnedSkillsComponent.generated.h"

class UWPlayerProgression;
class AController;

/** 캐릭터 수명의 적용 연결자. 영구 상태는 보유하지 않고 로컬 플레이어의 값을 구독한다. */
UCLASS()
class PROJECTW_API UWLearnedSkillsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWLearnedSkillsComponent();
	void BindToController(AController* Controller);
	void Unbind();
	float GetFirstAidBonus() const { return Benefits.FirstAidBonus; }
	static FWSkillTreeBenefits ReadBenefits(const AActor* Owner);
	/** 구조 성공과 근접 명중 확정 뒤에만 임시 상태를 갱신한다. 저장 대상이 아니다. */
	void NotifyRescueSuccess();
	float GetMovementMultiplier() const;
	float GetComboMultiplier(FName AbilityId, const FWSkillTreeBenefits& Snapshot) const;
	void RecordMeleeResult(FName AbilityId, bool bHit, bool bConsumedCombo);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Refresh();
	TWeakObjectPtr<UWPlayerProgression> Progression;
	FDelegateHandle ChangeHandle;
	FWSkillTreeBenefits Benefits;
	double RescueSpeedUntil = 0;
	double LastMeleeHitTime = -1000;
	FName LastMeleeAbility;
};
