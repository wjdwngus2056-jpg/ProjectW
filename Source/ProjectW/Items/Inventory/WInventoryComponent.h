// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/Items/Data/WItemDefinition.h"
#include "ProjectW/Items/Data/WItemCatalog.h"
#include "WInventoryTypes.h"
#include "WInventoryComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogWItems, Log, All);
DECLARE_MULTICAST_DELEGATE(FWInventoryChanged);

/** 개별 아이템 ID와 정의 ID를 분리한다. 슬롯은 보유 개체의 현재 위치이지 또 다른 개체가 아니다. */
struct FWOwnedItem
{
	FGuid Id;
	FName DefinitionId;
	FName SlotId;
	FGuid MissionId;
	bool bPermanent = false;
};

/** 장착할 때 새 ID를 만들고 해제할 때 제거한다. 보유 개체 ID와 수명을 공유하지 않는다. */
struct FWEquippedItem
{
	FGuid EquipmentId;
	FGuid ItemId;
	FName SlotId;
};

/** Actor별 보유·장착·해금 상태 소유자. 플레이어 입력/UI 없이 AI에도 조합할 수 있다. */
UCLASS(ClassGroup=(Items), meta=(BlueprintSpawnableComponent))
class PROJECTW_API UWInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWInventoryComponent();

	/** 미션 승인자가 시작/결과 확정에서 호출한다. 반복 시작은 중복 지급하지 않는다. */
	void BeginMission(FGuid AttemptId, bool bGrantDevelopmentItems);
	void EndMission();

	/** 신뢰된 획득 경로용. UI는 지급 API 대신 이동 요청만 보낸다. */
	bool TryGrantItem(FName DefinitionId);
	/** 로컬 플레이어 영구 상태를 Pawn의 보유/효과 개체로 복원한다. AI는 바인딩하지 않는다. */
	void BindProgression(AController* Controller);
	void UnbindProgression();
	/** 현재 보상·시도별 한 번만 회수하며 실패/중단에서 정리한다. */
	bool TryRecoverMaterial(FName DefinitionId, FGuid AttemptId, FGuid RewardId);
	const TMap<FName, int64>& GetRecoveredMaterials() const { return RecoveredMaterials; }
	FGuid GetActiveAttempt() const { return ActiveAttempt; }
	bool CanMoveItem(const FWItemMoveRequest& Request, FText& OutReason) const;
	bool TryMoveItem(const FWItemMoveRequest& Request, FText& OutReason);
	FWInventoryView GetSnapshot() const;

	/** 같은 써클·전체 태그·실제 지원 기능이 일치하는 장착물만 계산한다. */
	float GetSuppressionBonus(FName AbilityId, const FGameplayTagContainer& Tags, const FGameplayTagContainer& Features) const;
	/** 활성화 때 한 번 호출한다. 같은 써클·쿼리·모든 스탯 지원 조건을 통과한 값만 복사한다. */
	TArray<FWAbilityStatModifier> GetStatModifiers(FName AbilityId, const FGameplayTagContainer& Tags,
		const TArray<EWAbilityStat>& SupportedStats, const FGameplayTagContainer& Features) const;
	/** 향후 선택 보상도 지급/화면과 동일한 ID 조회를 사용한다. 상태 변경 권한은 없다. */
	const FWResolvedItemDefinition* FindDefinition(FName Id) const { return Catalog.Find(Id); }
	/** 현재 장착 구성에 대한 읽기 판정이다. 진행 중 실행의 확정 수치는 바꾸지 않는다. */
	EWRuneEffectState GetRuneEffectState(FGuid ItemId, FName AbilityId) const;
	FWInventoryChanged OnChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SyncPermanentRunes();
	bool LoadDefinitions();
	bool CanInteract() const;
	bool IsLocked(FName SlotId) const;
	bool IsCompatible(const FWItemDefinition& Item, const FWItemSlotDefinition& Slot) const;
	const FWOwnedItem* FindAt(FName SlotId) const;
	void NotifyChanged();
	EWRuneEffectState EvaluateRune(const FWOwnedItem& Item, FName AbilityId, const FGameplayTagContainer& Tags,
		const TArray<EWAbilityStat>& SupportedStats, const FGameplayTagContainer& Features) const;

	// 복사한 정의와 초기 해금은 캐릭터 수명이다. 미션 종료로 써클 해금까지 지우지 않는다.
	FWItemCatalog Catalog;
	TMap<FName, FWItemSlotDefinition> Slots;
	TMap<FName, FWCircleDefinition> Circles;
	TSet<FName> UnlockedCircles;
	TSet<FName> LockedSlots;
	TArray<FWOwnedItem> Items;
	TMap<FGuid, FWEquippedItem> Equipment;
	FGuid OwnerId;
	FGuid ActiveAttempt;
	int64 Revision = 0;
	TWeakObjectPtr<class UWPlayerProgression> Progression;
	TMap<FName, int64> RecoveredMaterials;
	TSet<FGuid> RecoveryReceipts;
	bool bMoving = false;
	bool bReady = false;
	bool bEnding = false;
	bool bMissionClosed = false;
};
