// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WBasicLoadoutWidget.h"
#include "WBasicLoadoutUIBridge.generated.h"

class UWMenuHost;
class UWPlayerProgression;
class UWSkillComponent;
class UWInventoryComponent;

/** HUD 수명으로 K 메뉴·현재 Pawn·진행 구독을 연결한다. 장착 승인은 진행 소유자에게 요청한다. */
UCLASS()
class PROJECTW_API UWBasicLoadoutUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	void Initialize(APlayerController* Owner, UWMenuHost* Host);
	void Shutdown();
	void ToggleLoadout();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void PawnChanged(APawn* OldPawn, APawn* NewPawn);
	void Opened(FName Id, UWMenuWidget* Menu);
	void Closed();
	void Refresh();
	void SelectSlot(FName Target);
	void Choose(FName Target, FName BasicId);
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<UWPlayerProgression> Progression;
	TWeakObjectPtr<UWSkillComponent> Skills;
	TWeakObjectPtr<UWInventoryComponent> Inventory;
	TWeakObjectPtr<UWBasicLoadoutWidget> Screen;
	FName SelectedTarget;
	FText Result;
	int64 PresentedRevision = 0;
};
