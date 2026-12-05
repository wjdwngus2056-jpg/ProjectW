// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WMissionRuntime.generated.h"

UENUM(BlueprintType)
enum class EWMissionPhase : uint8
{
	Preparing, InProgress, Succeeded, Failed, Returning,
	// 기존 enum 값은 유지하고 선택 연출·탈출 대기 단계를 별도로 추가한다.
	EntrySequence, ExtractionAvailable, ReturnSequence
};

/** 월드 참조가 없는 확정 결과. 성공 재화는 지급 영수증과 함께 확정한 값이다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWMissionResult
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly)
	FGuid AttemptId;

	UPROPERTY(BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(BlueprintReadOnly)
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly)
	int32 CompletedObjectives = 0;

	/** 결과 화면이 현재 월드의 정의 없이 완료 내역을 표시할 수 있도록 값으로 전달한다. */
	UPROPERTY(BlueprintReadOnly)
	int32 RequiredObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	FText Message;

	UPROPERTY(BlueprintReadOnly)
	int64 CurrencyReward = 0;
};

/** 미션의 조회·변경 알림 값. 월드 객체나 화면 정의를 포함하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWMissionStatus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid AttemptId;

	UPROPERTY(BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(BlueprintReadOnly)
	EWMissionPhase Phase = EWMissionPhase::Preparing;

	UPROPERTY(BlueprintReadOnly)
	int32 CompletedObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 RequiredObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	bool bRescueCompleted = false;

	UPROPERTY(BlueprintReadOnly)
	bool bHasResult = false;

	UPROPERTY(BlueprintReadOnly)
	FWMissionResult Result;

	UPROPERTY(BlueprintReadOnly)
	FText TravelError;
};
