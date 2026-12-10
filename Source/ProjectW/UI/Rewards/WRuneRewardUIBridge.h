// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WRuneRewardWidget.h"
#include "WRuneRewardUIBridge.generated.h"

class UWMenuHost;
class UWRuneRewardSession;
class AWRuneRewardPickup;

/** 현재 정의·태그·지원 스탯과 장착 관계를 표시 값으로 바꾼다. 게임플레이를 승인하지 않는다. */
PROJECTW_API TArray<FWRuneRewardCardView> WBuildRuneRewardCards(APawn* Player, const AWRuneRewardPickup& Reward);

/** HUD 수명의 구독/비동기 메뉴 연결자. Pawn 교체·메뉴 닫기·보상 종료에서 요청 연결을 해제한다. */
UCLASS()
class PROJECTW_API UWRuneRewardUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	void Initialize(APlayerController* OwnerController, UWMenuHost* Host);
	void Shutdown();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void PawnChanged(APawn* OldPawn, APawn* NewPawn);
	void SelectionChanged();
	void Opened(FName ScreenId, UWMenuWidget* Menu);
	void Closed();
	void Choose(FName RuneId);
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<UWRuneRewardSession> Session;
	TWeakObjectPtr<UWRuneRewardWidget> Screen;
	FGuid PresentedReward;
	bool bOpening = false;
	bool bOwnsMenu = false;
};
