// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "ProjectW/AbilitySystem/Presentation/WAttackTelegraph.h"
#include "ProjectW/AbilitySystem/Variants/WSpellUpgradeDefinition.h"
#include "WSkillComponent.generated.h"

class UWAbility;
struct FWSpellVariantDefinition;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FWAbilityEnded, FName, uint64, bool);
DECLARE_MULTICAST_DELEGATE(FWLoadoutChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FWMissionSpellEnhanced, FName);

/** 캐릭터별 서클 장착·Ability 인스턴스·쿨다운의 소유자다. 기존 AI 슬롯 요청도 같은 실행을 사용한다. */
UCLASS(ClassGroup = (Ability), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWSkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWSkillComponent();
	/** 근접 후딜은 Ability ID·장착 교체와 독립된 짧은 실행 제한이다. 미션 종료에서 정리한다. */
	void BeginActionRecovery(float Seconds);
	FWAbilityRequestResult TryActivateSlot(EWAbilitySlot Slot, const FVector& AimDirection);

	// 플레이어 위치 조준과 AI 대상 선택 모두 같은 검증·실행 ID 발급을 사용한다.
	FWAbilityRequestResult TryActivateSlot(EWAbilitySlot Slot, const FWAbilityContext& Request);
	void ReleaseSlot(EWAbilitySlot Slot, uint64 ExecutionId);
	void CancelAllAbilities();

	// 사망/미션 종료 담당 객체가 새 요청을 막고 현재 실행을 정리할 때 사용합니다.
	void SetSkillsEnabled(bool bEnabled);

	/** 장착 요청자의 사용 자격 판정 후 호출한다. 교체에도 스킬 ID별 쿨다운은 보존한다. */
	bool TryEquipAbility(EWAbilitySlot Slot, TSubclassOf<UWAbility> AbilityClass);

	/** 플레이어의 서클 구성 전체를 적용한다. 이동한 인스턴스와 ID별 쿨다운은 유지한다. */
	bool ApplyCircleLoadout(const TMap<FName, TSubclassOf<UWAbility>>& Classes,
		const TMap<FName, TSubclassOf<UWAbility>>& Utilities = {});
	/** 미션 진입의 초기 장착 직후 잠근다. 변주 오버레이에는 영향을 주지 않는다. */
	void LockLoadout() { bLoadoutLocked = true; }
	FName FindCircleForAbility(FName AbilityId) const;
	UWAbility* FindAbility(FName AbilityId) const;
	/** UI와 강화석은 입력 슬롯과 독립적인 실제 써클의 장착 인스턴스를 조회한다. */
	UWAbility* FindAbilityInCircle(FName CircleId) const;
	FWAbilityRequestResult TryActivateAbility(FName AbilityId, const FWAbilityContext& Request);
	void ReleaseAbility(FName AbilityId, uint64 ExecutionId);
	FWLoadoutChanged OnLoadoutChanged;

	/** 미션 변주·강화의 확정 뒤에만 알린다. 표시 연출은 구독자가 맡는다. */
	FWMissionSpellEnhanced OnMissionSpellEnhanced;

	/** 미션 실행만 덧씌운다. 원본 장착·입력·쿨다운을 바꾸지 않으며 초회 선택은 한 번이다. */
	bool CanApplyMissionVariant(const FWSpellVariantDefinition& Definition) const;
	bool ApplyMissionVariant(const FWSpellVariantDefinition& Definition, FName VariantId = NAME_None);
	/** 후보와 확정은 같은 슬롯·기본형·써클·변주 관계를 검사한다. 강화는 슬롯당 한 번이다. */
	bool CanApplyMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const;
	bool ApplyMissionUpgrade(FName UpgradeId, const FWSpellUpgradeDefinition& Definition);
	const FWSpellUpgradeDefinition* FindMissionUpgrade(FName BaseAbilityId) const;
	/** 현재 장착과 일치하는 미션 확정 상태만 읽는다. UI에 별도 강화 카운터를 두지 않는다. */
	const FWMissionSpellState* FindMissionSpellState(FName BaseAbilityId) const;
	uint8 GetMissionEnhancementStage(FName BaseAbilityId) const;

	FName ResolveMissionSlot(FName BaseAbilityId) const;
	void ClearMissionVariants();

	/** 슬롯 외 AI 구성도 같은 실행·쿨다운·취소 경로를 사용한다. */
	bool HasActiveAbility() const;

	/** Blueprint는 먼저 구독한 뒤 현재 목록으로 초기화한다. 종료 이벤트 후에는 해당 ID만 제거한다. */
	UPROPERTY(BlueprintAssignable, Category = "Ability|Telegraph")
	FWAttackTelegraphChanged OnAttackTelegraphChanged;

	UFUNCTION(BlueprintPure, Category = "Ability|Telegraph")
	TArray<FWAttackTelegraph> GetActiveAttackTelegraphs() const { return AttackTelegraphs; }

	UFUNCTION(BlueprintPure, Category = "Ability")
	UWAbility* GetEquippedAbility(EWAbilitySlot Slot) const;

	UFUNCTION(BlueprintPure, Category = "Ability")
	float GetCooldownRemaining(FName AbilityId) const;

	/** 시작할 때 확정된 총시간이다. 강화/장착 변경 중에도 진행 중인 쿨다운의 기준을 보존한다. */
	UFUNCTION(BlueprintPure, Category = "Ability")
	float GetCooldownDuration(FName AbilityId) const;

	FWAbilityEnded OnAbilityEnded;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	friend class UWAbility;
	void InitializeSlot(EWAbilitySlot Slot, TSubclassOf<UWAbility> AbilityClass);
	UWAbility* FindBaseAbility(FName AbilityId) const;
	bool OwnsAbility(const UWAbility& Ability) const;
	void ReleaseInstance(FName AbilityId, uint64 ExecutionId);
	FWAbilityRequestResult ActivateInstance(UWAbility* Ability, const FWAbilityContext& Request);
	EWAbilityRequestStatus CanUseAbility(const UWAbility& Ability) const;
	void StartAbilityCooldown(const UWAbility& Ability, float Duration);
	int32 BeginTelegraph(const UWAbility& Ability, FWAttackTelegraph Snapshot);
	void ActivateTelegraph(uint64 ExecutionId, int32 TelegraphId);
	void UpdateTelegraphSubAreas(uint64 ExecutionId, int32 TelegraphId, const TArray<FWAttackFootprint>& SubAreas);
	void EndTelegraphs(uint64 ExecutionId, bool bCancelled);

	/** 초기 장착 정의만 배치별로 재정의한다. 실행 인스턴스·교체·쿨다운은 기존 공통 경로가 소유한다. */
	UPROPERTY(EditAnywhere, Category = "Ability")
	TSubclassOf<UWAbility> BasicAbilityClass;

	UPROPERTY(EditAnywhere, Category = "Ability")
	TSubclassOf<UWAbility> SpecialAbilityClass;

	/** 보스 등의 슬롯 외 공격 정의다. 프로필은 이 목록의 ID를 선택하며 실행을 직접 구현하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Ability|AI")
	TArray<TSubclassOf<UWAbility>> AdditionalAbilityClasses;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWAbility>> AdditionalAbilities;

	UPROPERTY(Transient)
	TArray<FWAttackTelegraph> AttackTelegraphs;

	int32 LastTelegraphId = 0;

	UPROPERTY(Transient)
	TMap<EWAbilitySlot, TObjectPtr<UWAbility>> EquippedAbilities;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UWAbility>> CircleAbilities;

	/** 써클을 사용하지 않는 기본형도 같은 실행·취소 경로를 사용한다. 강화석 연결은 만들지 않는다. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UWAbility>> UtilityAbilities;

	/** 런타임 오버레이만 보유한다. 기본 장착 맵과 영구 진행도에는 기록하지 않는다. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UWAbility>> MissionAbilities;

	UPROPERTY(Transient)
	TMap<FName, FWMissionSpellState> MissionSpellStates;

	// 기존 AI 구성도 현재 장착 인스턴스와 서클 관계를 초기화해 사용한다.
	TMap<FName, FName> LegacyCircles;

	// 슬롯이 아닌 안정적인 스킬 ID에 기록합니다. 장착 변경과 별개인 캐릭터 수명 상태입니다.
	TMap<FName, double> CooldownEndTimes;
	TMap<FName, float> CooldownDurations;
	uint64 LastExecutionId = 0;
	double ActionRecoveryUntil = 0;
	bool bSkillsEnabled = true;
	bool bCancelling = false;
	bool bEndingPlay = false;
	bool bLoadoutLocked = false;
};
