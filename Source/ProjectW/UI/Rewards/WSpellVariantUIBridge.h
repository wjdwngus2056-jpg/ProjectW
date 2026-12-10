// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WRuneRewardWidget.h"
#include "WSpellVariantUIBridge.generated.h"

class UWMenuHost;
class UWMissionVariantComponent;

/** 기존 선택 카드/메뉴 호스트에 변주 표시값과 선택 요청만 연결한다. HUD 수명으로 구독을 정리한다. */
UCLASS()
class PROJECTW_API UWSpellVariantUIBridge : public UActorComponent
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
	void Choose(FName VariantId);
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<UWMissionVariantComponent> Session;
	TWeakObjectPtr<UWRuneRewardWidget> Screen;
	FGuid PresentedReward;
	bool bOpening = false;
	bool bOwnsMenu = false;
};
