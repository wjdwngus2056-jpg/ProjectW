// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "ProjectW/Items/Crafting/WRuneCrafting.h"
#include "WProgressionState.generated.h"

/** 성공 시도 영수증. 같은 AttemptId를 다시 받아도 최초 확정 금액을 반환한다. */
USTRUCT()
struct PROJECTW_API FWProgressionRewardReceipt
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName MissionId;

	UPROPERTY(SaveGame)
	int64 BaseAmount = 0;

	UPROPERTY(SaveGame)
	int64 GrantedAmount = 0;

	/** 성공 탈출로 확정한 재료. 거점 지급과 소비 표시를 같은 저장에서 확정한다. */
	UPROPERTY(SaveGame)
	TMap<FName, int64> RecoveredMaterials;

	UPROPERTY(SaveGame)
	bool bMaterialsSettled = false;

	/** 실제 지정 구조를 완료한 성공 시도만 기록한다. 정산 전에는 훈련 권한이 없다. */
	UPROPERTY(SaveGame)
	TSet<FName> RescuedNpcIds;

	UPROPERTY(SaveGame)
	bool bNpcsSettled = false;
};

/** 한 플레이어의 영구 진행. 미션 한정 강화석·실행 상태·월드 참조를 포함하지 않는다. */
USTRUCT()
struct PROJECTW_API FWProgressionState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int64 Currency = 0;

	/** 구형 저장은 빈 합류로 이행한다. 과거 구조·퇴역 습득에서 추정하지 않는다. */
	UPROPERTY(SaveGame)
	int32 NpcProgressionVersion = 0;

	UPROPERTY(SaveGame)
	TSet<FName> RecruitedNpcIds;

	UPROPERTY(SaveGame)
	TSet<FName> LearnedNodes;

	/** 폐기한 트리의 습득 이력은 보관만 한다. 새 패시브 효과·기본형 자격에는 적용하지 않는다. */
	UPROPERTY(SaveGame)
	TSet<FName> ArchivedLearnedNodes;

	UPROPERTY(SaveGame)
	TMap<EWAbilitySlot, FName> EquippedNodes;

	/** 0은 구형 입력 슬롯, 1은 트리 기반 써클, 2는 독립 기본형이다. 한 번의 거래로 이행한다. */
	UPROPERTY(SaveGame)
	int32 LoadoutVersion = 0;

	UPROPERTY(SaveGame)
	TMap<FName, FName> CircleNodes;

	/** 써클 이동에도 보존하는 기본형 참조. 입력 역할과 실제 써클 위치를 분리한다. */
	UPROPERTY(SaveGame)
	TMap<FName, FName> HotbarNodes;

	UPROPERTY(SaveGame)
	TMap<FGuid, FWProgressionRewardReceipt> RewardReceipts;

	UPROPERTY(SaveGame)
	TMap<FName, int64> RuneMaterials;

	UPROPERTY(SaveGame)
	TMap<FGuid, FWPermanentRune> PermanentRunes;
};

/** 버전과 상태를 함께 직렬화한다. 저장 서비스가 검증한 사본만 런타임에 게시한다. */
UCLASS()
class PROJECTW_API UWProgressionSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 SchemaVersion = 4;

	UPROPERTY(SaveGame)
	int64 Revision = 0;

	UPROPERTY(SaveGame)
	FWProgressionState State;
};

UENUM(BlueprintType)
enum class EWProgressionResult : uint8
{
	Accepted,
	AlreadyLearned,
	MissingPrerequisite,
	InsufficientCurrency,
	UnknownNode,
	InvalidDefinition,
	InvalidState,
	InvalidReward,
	AlreadyRewarded,
	Overflow,
	SaveFailed,
	Unavailable,
	Busy,
	StaleRequest,
	WrongSlot,
	NotLearned,
	InsufficientMaterials,
	InventoryFull
};
