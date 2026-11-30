// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WMissionGameState.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FWMissionStateChanged, const FWMissionStatus&);

/** 현재 시도의 조회 원본. 변경과 판정은 미션 GameMode만 수행한다. */
UCLASS()
class PROJECTW_API AWMissionGameState : public AGameState
{
	GENERATED_BODY()

public:
	/** 초기 연결에서도 알림과 같은 타입의 현재 값을 반환한다. */
	FWMissionStatus GetStatusSnapshot() const;

	// 구독자와 화면 종류를 알지 않고 확정한 상태 변경만 값으로 알린다.
	FWMissionStateChanged OnMissionStateChanged;

	UFUNCTION(BlueprintPure)
	EWMissionPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure)
	FGuid GetAttemptId() const { return AttemptId; }

	UFUNCTION(BlueprintPure)
	FName GetMissionId() const { return MissionId; }

	/** 알림 수신 여부에 의존하지 않는 정식·임시 UI 공용 진행 조회다. */
	UFUNCTION(BlueprintPure)
	int32 GetCompletedObjectives() const { return CompletedObjectiveIds.Num(); }

	UFUNCTION(BlueprintPure)
	int32 GetRequiredObjectives() const { return RequiredObjectives; }

	UFUNCTION(BlueprintPure)
	bool AreRequiredObjectivesComplete() const { return RequiredObjectives > 0 && GetCompletedObjectives() == RequiredObjectives; }

	/** 마지막 목표는 성공 대신 탈출 대기를 연다. 연출·결과 동안에는 플레이가 닫힌다. */
	UFUNCTION(BlueprintPure, Category = "Mission")
	bool IsExtractionAvailable() const { return Phase == EWMissionPhase::ExtractionAvailable; }

	UFUNCTION(BlueprintPure)
	bool HasResult() const { return bHasResult; }

	UFUNCTION(BlueprintPure)
	bool IsObjectiveCompleted(FName Id) const { return CompletedObjectiveIds.Contains(Id); }

	UFUNCTION(BlueprintPure)
	FWMissionResult GetResult() const { return Result; }

	UFUNCTION(BlueprintPure)
	FText GetTravelError() const { return TravelError; }

private:
	friend class AWMissionGameMode;

	/** GameMode가 변경을 확정한 뒤 호출하여 중간 상태를 공개하지 않는다. */
	void NotifyStateChanged();

	UPROPERTY(VisibleInstanceOnly)
	EWMissionPhase Phase = EWMissionPhase::Preparing;

	UPROPERTY(VisibleInstanceOnly)
	FGuid AttemptId;

	UPROPERTY(VisibleInstanceOnly)
	FName MissionId;

	/** 현재 시도에서 수락한 고유 ID만 보관하며 중복 보고를 다시 집계하지 않는다. */
	UPROPERTY(VisibleInstanceOnly)
	TArray<FName> CompletedObjectiveIds;

	UPROPERTY(VisibleInstanceOnly)
	int32 RequiredObjectives = 0;

	UPROPERTY(VisibleInstanceOnly)
	bool bHasResult = false;

	UPROPERTY(VisibleInstanceOnly)
	FWMissionResult Result;

	UPROPERTY(VisibleInstanceOnly)
	FText TravelError;
};
