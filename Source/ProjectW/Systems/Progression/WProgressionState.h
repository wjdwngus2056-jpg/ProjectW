// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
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
};

/** 한 플레이어의 영구 진행. 미션 한정 강화석·실행 상태·월드 참조를 포함하지 않는다. */
USTRUCT()
struct PROJECTW_API FWProgressionState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int64 Currency = 0;

	UPROPERTY(SaveGame)
	TSet<FName> LearnedNodes;

	UPROPERTY(SaveGame)
	TMap<EWAbilitySlot, FName> EquippedNodes;

	/** 0은 구형 기본/특수 슬롯 저장이다. 한 번의 저장 거래로만 이행한다. */
	UPROPERTY(SaveGame)
	int32 LoadoutVersion = 0;

	UPROPERTY(SaveGame)
	TMap<FName, FName> CircleNodes;

	/** 서클 이동에도 보존하는 노드 참조. 미장착 노드는 단축바에서 비활성 상태로 남는다. */
	UPROPERTY(SaveGame)
	TMap<FName, FName> HotbarNodes;

	UPROPERTY(SaveGame)
	TMap<FGuid, FWProgressionRewardReceipt> RewardReceipts;
};

/** 버전과 상태를 함께 직렬화한다. 저장 서비스가 검증한 사본만 런타임에 게시한다. */
UCLASS()
class PROJECTW_API UWProgressionSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 SchemaVersion = 2;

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
	NotLearned
};
