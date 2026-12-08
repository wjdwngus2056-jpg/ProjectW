// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WAbilityContext.h"
#include "UObject/Object.h"
#include "WAbility.generated.h"

class AActor;
class UWSkillComponent;

/** 클래스 기본값은 정의, 컴포넌트가 소유한 인스턴스는 한 캐릭터의 실행 상태입니다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWAbility : public UObject
{
	GENERATED_BODY()

public:
	virtual UWorld* GetWorld() const override;

	UFUNCTION(BlueprintPure, Category = "Ability")
	FName GetAbilityId() const { return AbilityId; }

	UFUNCTION(BlueprintPure, Category = "Ability")
	EWAbilityState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Ability")
	FGameplayTagContainer GetAbilityTags() const { return AbilityTags; }

	uint64 GetActiveExecutionId() const { return ActiveContext.ExecutionId; }

	// 해금·장착 정의 검사도 실행 컴포넌트와 같은 기준을 사용한다.
	EWAbilitySlot GetAllowedSlot() const { return AllowedSlot; }
	bool IsDefinitionValid() const;

	// AI가 사용할 접근 거리 힌트다. 최종 사거리 승인은 자식 Ability가 다시 수행한다.
	virtual float GetAIUseRange() const { return 0; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const { return true; }
	virtual void OnActivate(const FWAbilityContext& Context);
	virtual void OnInputReleased(uint64 ExecutionId) {}
	virtual void OnEnd(bool bCancelled) {}

	AActor* GetAbilityOwner() const;
	/** 활성화 때 고정한 보정이다. 장착 변경은 다음 실행부터 반영된다. */
	float GetExecutionSuppressionBonus() const { return ExecutionSuppressionBonus; }
	bool CommitAbility(uint64 ExecutionId);
	void EndAbility(uint64 ExecutionId);
	void CancelAbility(uint64 ExecutionId);
	bool IsCommittedExecution(uint64 ExecutionId) const;

	/** 유지 실행의 최신 조준을 읽는다. 요청자가 연결을 잃었거나 실행 ID가 바뀌면 실패한다. */
	bool ReadExecutionAim(uint64 ExecutionId, FWAbilityAim& OutAim) const;

	UPROPERTY(EditDefaultsOnly, Category = "Ability")
	FName AbilityId;

	UPROPERTY(EditDefaultsOnly, Category = "Ability")
	FGameplayTagContainer AbilityTags;

	/** 태그 분류와 별개인 실제 구현 지원 기능. 자식이 지원하는 기능만 선언한다. */
	UPROPERTY(VisibleDefaultsOnly, Category = "Ability")
	FGameplayTagContainer SupportedModifierFeatures;

	UPROPERTY(EditDefaultsOnly, Category = "Ability")
	EWAbilitySlot AllowedSlot = EWAbilitySlot::BasicAttack;

	UPROPERTY(EditDefaultsOnly, Category = "Ability", meta = (ClampMin = "0.0"))
	float BaseCooldownSeconds = 0.0f;

private:
	friend class UWSkillComponent;

	EWAbilityRequestStatus TryActivate(const FWAbilityContext& Context);
	void ReleaseAbility(uint64 ExecutionId);
	void FinishAbility(uint64 ExecutionId, bool bCancelled);

	EWAbilityState State = EWAbilityState::Idle;
	FWAbilityContext ActiveContext;
	float ExecutionCooldownSeconds = 0.0f;
	float ExecutionSuppressionBonus = 0.0f;
};
