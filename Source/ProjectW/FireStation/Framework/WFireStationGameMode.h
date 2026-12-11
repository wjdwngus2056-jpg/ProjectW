// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "Engine/EngineBaseTypes.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WFireStationGameMode.generated.h"

class UDataTable;
class AWTrainingNpc;
struct FWMissionDefinition;

/** 게시판이 표시할 한 건의 미션 정의 값이다. */
struct FWStationMissionOffer
{
	FName MissionId;
	FText DisplayName;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FWStationMissionBoardRequested, APlayerController*);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FWStationTrainingRequested, APlayerController*, AWTrainingNpc*, FGuid);

/** 이번 거점 방문의 미션 목록, 선택과 출동 조건을 소유한다. */
UCLASS()
class PROJECTW_API AWFireStationGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AWFireStationGameMode();
	FName GetSelectedMissionId() const { return SelectedMissionId; }
	FText GetSelectedMissionDisplayName() const;
	bool HasLastResult() const { return bHasLastResult; }
	const FWMissionResult& GetLastResult() const { return LastResult; }
	FText GetTravelError() const { return TravelError; }

	/** 거점에 진입할 때 정한 제안 목록이다. 게시판을 다시 열어도 재추첨하지 않는다. */
	const TArray<FWStationMissionOffer>& GetMissionOffers() const { return MissionOffers; }
	bool CanOpenMissionBoard(const APlayerController* Requester) const;
	bool RequestMissionBoard(APlayerController* Requester);
	FWStationMissionBoardRequested OnMissionBoardRequested;
	FWStationTrainingRequested OnTrainingRequested;
	bool IsMissionTravelRequested() const { return bMissionTravelRequested; }

	/** 이번 제안 목록의 유효한 미션만 선택한다. 실패 시 기존 선택을 보존한다. */
	bool SelectMission(FName MissionId);

	/** 현재 선택된 미션으로 출동을 요청할 수 있는지 조회한다. */
	bool CanStartSelectedMission() const;

	/** 선택된 미션을 다시 검증하고 맵 이동을 요청한다. true는 이동 요청 수락을 뜻한다. */
	bool TryStartSelectedMission();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UDataTable> MissionDataTable = nullptr;

	/** 거점 진입마다 게시판에 제안할 최대 미션 수다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mission", meta = (ClampMin = "0"))
	int32 MissionOfferCount = 3;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mission")
	FName SelectedMissionId = NAME_None;

	/** 맵 이동 요청 이후 다른 포탈의 중복 요청과 미션 선택 변경을 막는다. */
	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "Mission")
	bool bMissionTravelRequested = false;

private:
	void GenerateMissionOffers();
	const FWMissionDefinition* FindMissionDefinition(FName MissionId) const;
	const FWMissionDefinition* GetSelectedMissionDefinition() const;
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);

	TArray<FWStationMissionOffer> MissionOffers;

	UPROPERTY(Transient) FWMissionResult LastResult;
	UPROPERTY(Transient) FText TravelError;
	bool bHasLastResult = false;
	FDelegateHandle TravelFailureHandle;
};
