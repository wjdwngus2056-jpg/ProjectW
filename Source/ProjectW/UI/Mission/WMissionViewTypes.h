// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WMissionViewTypes.generated.h"

/** 미션 HUD의 표시 전용 계약. 게임플레이 객체와 정의 테이블 참조를 넣지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWMissionHUDView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bHasHealth = false;

	UPROPERTY(BlueprintReadOnly)
	float Health = 0;

	UPROPERTY(BlueprintReadOnly)
	float MaxHealth = 0;

	UPROPERTY(BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(BlueprintReadOnly)
	int32 CompletedObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 RequiredObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	bool bExtractionAvailable = false;

	UPROPERTY(BlueprintReadOnly)
	FText Guidance;

	UPROPERTY(BlueprintReadOnly)
	FText Interaction;

	/** 실제 단축바와 사용자 키 설정의 표시 사본이다. */
	UPROPERTY(BlueprintReadOnly)
	FText Hotbar;
};

/** 결과와 복귀 가능 여부의 표시 값. 버튼은 요청만 보내고 값을 수정하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWMissionResultView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(BlueprintReadOnly)
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly)
	int32 CompletedObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 RequiredObjectives = 0;

	UPROPERTY(BlueprintReadOnly)
	FText Message;

	UPROPERTY(BlueprintReadOnly)
	FText ReturnStatus;

	UPROPERTY(BlueprintReadOnly)
	FText TravelError;

	UPROPERTY(BlueprintReadOnly)
	bool bCanReturn = false;

	UPROPERTY(BlueprintReadOnly)
	int64 CurrencyReward = 0;
};
