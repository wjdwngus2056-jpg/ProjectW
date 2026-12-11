// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WTrainingUIBridge.generated.h"

class AWTrainingNpc;
class AWFireStationGameMode;
class UWMenuHost;
class UWMenuWidget;
class UWTrainingWidget;
class UWPlayerProgression;
struct FWTrainingRequest;

/** HUD 수명의 NPC 훈련 연결자. 도메인의 상호작용 요청을 MenuHost와 표시 값으로 변환한다. */
UCLASS()
class PROJECTW_API UWTrainingUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	void Initialize(APlayerController* Owner, UWMenuHost* Host);
	void Shutdown();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Open(APlayerController* Requester, AWTrainingNpc* Npc, FGuid Token);
	void Opened(FName Id, UWMenuWidget* Widget);
	void Closed();
	void Refresh();
	void ValidateSession();
	void Train(const FWTrainingRequest& Request);

	UFUNCTION()
	void PawnChanged(APawn* OldPawn, APawn* NewPawn);

	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<AWFireStationGameMode> Station;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<AWTrainingNpc> Source;
	TWeakObjectPtr<UWTrainingWidget> Screen;
	TWeakObjectPtr<UWPlayerProgression> Progression;
	FGuid SessionId;
	FTimerHandle SessionTimer;
	bool bOwnsMenu = false;
};
