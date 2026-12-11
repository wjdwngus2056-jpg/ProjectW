// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeRules.h"
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"
#include "ProjectW/FireStation/Training/WTrainingDefinition.h"
#include "WPlayerProgression.generated.h"

struct FWMissionResult;
class AWTrainingNpc;

DECLARE_LOG_CATEGORY_EXTERN(LogWProgression, Log, All);
DECLARE_MULTICAST_DELEGATE(FWProgressionChanged);

/** 정의 경로만 설정한다. 보상량·효과 수치는 각 도메인 정의에 둔다. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWProgressionSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="Progression")
	TSoftObjectPtr<UDataTable> NodeTable;
};

/** 로컬 플레이어별 영구 상태의 소유자. 전투·미션 한정 상태는 캐릭터와 미션이 소유한다. */
UCLASS()
class PROJECTW_API UWPlayerProgression : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	bool IsReady() const { return bReady; }
	const FString& GetError() const { return LastError; }
	const FWProgressionState& GetState() const { return State; }
	const FWSkillTreeRules& GetRules() const { return Rules; }
	const FWCircleLoadoutRules& GetLoadoutRules() const { return LoadoutRules; }
	const FGuid& GetOwnerId() const { return OwnerId; }
	int64 GetRevision() const { return Revision; }
	FWSkillTreeBenefits GetBenefits() const;

	/** 화면 표시와 독립적으로 현재 플레이어가 거점에 있을 때만 장착 요청을 허용한다. */
	bool CanEditLoadout() const;
	EWProgressionResult TryChooseBasic(FGuid RequestOwner, int64 RequestRevision, FName BasicId, FName Target);

	/** NPC 상호작용 세션·현재 거리·소유자·선행을 검증하고 비용과 습득을 한 저장으로 확정한다. */
	EWProgressionResult CanTrain(const AWTrainingNpc* Source, const FWTrainingRequest& Request) const;
	EWProgressionResult TryTrain(AWTrainingNpc* Source, const FWTrainingRequest& Request);
	const FWTrainingRules& GetTrainingRules() const { return TrainingRules; }
	EWProgressionResult TryEquip(const FWLearnedSkillDrag& Request, EWAbilitySlot TargetSlot);
	EWProgressionResult TryPlaceSkill(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar);
	EWProgressionResult CanPlaceSkill(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar) const;

	/** 미션 승인자가 확정하려는 성공 값만 받는다. UI에는 보상 쓰기 API를 노출하지 않는다. */
	EWProgressionResult TryRewardSuccess(const FWMissionResult& Result, int64 BaseAmount, int64& GrantedAmount,
		const TMap<FName, int64>& RecoveredMaterials = {}, const TSet<FName>& RescuedNpcIds = {});
	/** 거점 정산/가공/영구 이동은 저장 성공 뒤만 게시한다. 오래된 UI 요청은 거부한다. */
	bool HasPendingMaterials() const;
	bool HasPendingSettlement() const;
	EWProgressionResult TrySettleMaterials();
	EWProgressionResult TryCraftRune(FGuid RequestOwner, int64 RequestRevision, FName RecipeId);
	EWProgressionResult TryMovePermanentRune(FGuid RequestOwner, int64 RequestRevision, FGuid ItemId, FName Source, FName Target);
	const FWRuneCraftingRules& GetCraftingRules() const { return CraftingRules; }
	FWProgressionChanged OnChanged;

private:
	EWProgressionResult Commit(const FWProgressionState& Candidate);
	FWTrainingRules TrainingRules;
	FWRuneCraftingRules CraftingRules;
	FWSkillTreeRules Rules;
	FWCircleLoadoutRules LoadoutRules;
	FWProgressionState State;
	FString Slot;
	FString LastError;
	FGuid OwnerId;
	int64 Revision = 0;
	bool bReady = false;
	bool bTransaction = false;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> NodeTable;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> BasicTable;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> NpcTable;

	// 규칙이 참조하는 효과 에셋을 로컬 플레이어 수명 동안 유지한다.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWSkillTreeEffect>> EffectDefinitions;
};
