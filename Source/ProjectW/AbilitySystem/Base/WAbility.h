// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WAbilityContext.h"
#include "ProjectW/AbilitySystem/Modifiers/WAbilityStats.h"
#include "UObject/Object.h"
#include "ProjectW/AbilitySystem/Presentation/WAttackTelegraph.h"
#include "ProjectW/AbilitySystem/Combat/WAbilityHitEffect.h"
#include "WAbility.generated.h"

class AActor;
class UWSkillComponent;
struct FWSpellVariantDefinition;
struct FWSpellUpgradeDefinition;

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
	/** 태그와 별개인 실제 수신점 계약. 자식은 사용하는 스탯만 추가한다. */
	virtual TArray<EWAbilityStat> GetSupportedStats() const { return { EWAbilityStat::CooldownSeconds }; }
	virtual bool SupportsHitEffects() const { return false; }
	const FGameplayTagContainer& GetSupportedModifierFeatures() const { return SupportedModifierFeatures; }

	// AI가 사용할 접근 거리 힌트다. 최종 사거리 승인은 자식 Ability가 다시 수행한다.
	virtual float GetAIUseRange() const { return 0; }

	/** 비활성 인스턴스에만 적용한다. 고유 설정 지원은 자식이 검증하며 CDO는 수정하지 않는다. */
	virtual bool ConfigureMissionVariant(const FWSpellVariantDefinition& Definition);
	virtual bool SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const;
	/** 고유 후속 설정은 수신점이 있는 자식만 허용한다. 공통 수치/명중 효과 검사는 컴포넌트가 담당한다. */
	virtual bool SupportsMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const;

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const { return true; }
	virtual void OnActivate(const FWAbilityContext& Context);
	virtual void OnInputReleased(uint64 ExecutionId) {}
	virtual void OnEnd(bool bCancelled) {}

	AActor* GetAbilityOwner() const;
	/** 활성화 때 고정한 보정이다. 장착 변경은 다음 실행부터 반영된다. */
	float GetExecutionStat(EWAbilityStat Stat, float Base) const { return WAbilityStats::Resolve(Stat, Base, ExecutionModifiers); }
	const TArray<FWAbilityHitEffect>& GetExecutionHitEffects() const { return ExecutionHitEffects; }
	FDataTableRowHandle GetExecutionImpactCue(const FDataTableRowHandle& Base) const { return ExecutionImpactCue.IsNull() ? Base : ExecutionImpactCue; }
	bool CommitAbility(uint64 ExecutionId);
	void EndAbility(uint64 ExecutionId);
	void CancelAbility(uint64 ExecutionId);
	bool IsCommittedExecution(uint64 ExecutionId) const;

	/** 자식이 판정에 사용할 스냅샷만 게시한다. 종료·취소는 공통 부모가 빠짐없이 알린다. */
	int32 BeginAttackTelegraph(FWAttackTelegraph Snapshot);
	void ActivateAttackTelegraph(int32 TelegraphId);
	void UpdateAttackTelegraphSubAreas(int32 TelegraphId, const TArray<FWAttackFootprint>& SubAreas);
	/** 공격 판정이 끝난 뒤 회복 실행만 남길 때 위험 예고를 먼저 닫는다. */
	void FinishAttackTelegraphs();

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
	TArray<FWAbilityStatModifier> ExecutionModifiers;

	/** 미션 오버레이가 소유한 변주 정의 사본. 활성화마다 실행 보정에 합친다. */
	TArray<FWAbilityStatModifier> VariantModifiers;

	/** 명중/연출도 이번 실행의 값이다. 다음 보상과 비행 중 탄은 서로 참조하지 않는다. */
	UPROPERTY(Transient)
	TArray<FWAbilityHitEffect> ExecutionHitEffects;

	UPROPERTY(Transient)
	FDataTableRowHandle ExecutionImpactCue;
};
