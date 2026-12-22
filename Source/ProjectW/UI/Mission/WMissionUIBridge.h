// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WMissionViewTypes.h"
#include "WMissionUIBridge.generated.h"

class AWMissionGameState;
class AWFireStationGameMode;
class UWHealthComponent;
class UWSkillComponent;
class UDataTable;
class UWMissionHUDWidget;
class UWMissionResultWidget;
class UWMissionBoardWidget;
class AGameStateBase;
class UWMenuHost;
class UWMenuWidget;
struct FStreamableHandle;

DECLARE_MULTICAST_DELEGATE(FWMissionHUDMenuRequested);

/** 로컬 HUD 수명의 연결자. 도메인 구독·값 변환·화면 등록 로드와 복귀 요청만 담당한다. */
UCLASS()
class PROJECTW_API UWMissionUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UWMissionUIBridge();

	/** 현재 상태를 먼저 확보하고, 늦은 화면 로드에도 최신 스냅샷을 전달한다. */
	void Initialize(APlayerController* OwnerController, UWMenuHost* Host = nullptr);
	void Shutdown();
	void RequestReturn();

	/** HUD 클릭과 키보드는 HUD 소유자의 같은 메뉴 진입 경로를 사용한다. */
	FWMissionHUDMenuRequested OnLoadoutRequested;
	FWMissionHUDMenuRequested OnInventoryRequested;

	bool IsMissionActive() const { return MissionState.IsValid(); }
	bool HasResult() const { return MissionStatus.bHasResult; }
	bool HasHUDScreen() const { return HUDWidget != nullptr; }
	bool HasResultScreen() const { return ResultWidget != nullptr; }
	const FWMissionHUDView& GetHUDView() const { return HUDView; }
	const FWMissionResultView& GetResultView() const { return ResultView; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Pawn/GameState 변경 때 이전 소유자의 구독을 먼저 해제한다. */
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void HandleGameStateSet(AGameStateBase* NewState);
	void HandleMissionChanged(const FWMissionStatus& Value);
	void UpdateHealth(float Current, float Maximum);
	void RefreshViews();
	void RefreshInteraction();
	void LoadRegistry();
	void RefreshScreens();
	void LoadScreen(bool bResult);
	void CloseScreen(bool bResult);
	void ReportRegistrationError(const FString& Message);

	/** 거점 요청을 로컬 메뉴와 연결한다. 제안·선택 검증은 거점 GameMode가 담당한다. */
	void OpenMissionBoard(APlayerController* Requester);
	void HandleMenuOpened(FName Id, UWMenuWidget* Widget);
	void HandleMenuClosed();
	void SelectBoardMission(FName MissionId);

	// 이 연결자 밖으로 게임플레이 참조를 내보내지 않는다.
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<AWFireStationGameMode> StationMode;
	TWeakObjectPtr<UWMissionBoardWidget> MissionBoard;
	TWeakObjectPtr<AWMissionGameState> MissionState;
	TWeakObjectPtr<UWHealthComponent> HealthSource;
	TWeakObjectPtr<UWSkillComponent> SkillSource;
	FDelegateHandle MissionHandle;
	FDelegateHandle HealthHandle;
	FDelegateHandle GameStateHandle;
	FTimerHandle InteractionTimer;
	FWMissionStatus MissionStatus;
	FWMissionHUDView HUDView;
	FWMissionResultView ResultView;
	bool bActive = false;
	bool bResultInput = false;
	bool bRegistryRequested = false;
	bool bHUDRequested = false;
	bool bResultRequested = false;
	uint64 Lifetime = 0;
	uint64 HUDRequest = 0;
	uint64 ResultRequest = 0;
	TSharedPtr<FStreamableHandle> TableLoad;
	TSharedPtr<FStreamableHandle> HUDLoad;
	TSharedPtr<FStreamableHandle> ResultLoad;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Registry;

	UPROPERTY(Transient)
	TObjectPtr<UWMissionHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWMissionResultWidget> ResultWidget;
};
