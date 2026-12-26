// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WMissionViewTypes.generated.h"

/** HUD 항목도 정의/실행 객체 대신 표시 사본만 받는다. */
USTRUCT(BlueprintType)
struct FWUIActionView
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly)
    FName Id;

    UPROPERTY(BlueprintReadOnly)
    FText Name;

    UPROPERTY(BlueprintReadOnly)
    FText Description;

    UPROPERTY(BlueprintReadOnly)
    FText Key;

    UPROPERTY(BlueprintReadOnly)
    TSoftObjectPtr<UTexture2D> Icon;

    /** 술법 창과 같은 미션 상태에서 읽는 0/1/2단계 표시 사본이다. */
    UPROPERTY(BlueprintReadOnly)
    uint8 EnhancementStage = 0;

    UPROPERTY(BlueprintReadOnly)
    float Cooldown = 0;

    /** 실제 쿨다운 시작 때 확정한 총시간이며 표시 비율 계산에만 사용한다. */
    UPROPERTY(BlueprintReadOnly)
    float CooldownDuration = 0;

    UPROPERTY(BlueprintReadOnly)
    bool bAvailable = false;
};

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

	/** 새 Pawn의 초기 체력을 이전 Pawn의 피해 잔상과 연결하지 않도록 구분한다. */
	UPROPERTY(BlueprintReadOnly)
	int32 HealthSourceRevision = 0;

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

    UPROPERTY(BlueprintReadOnly)
    TArray<FWUIActionView> Actions;

    UPROPERTY(BlueprintReadOnly)
    bool bInStation = false;

    UPROPERTY(BlueprintReadOnly)
    FText StationMission;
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
