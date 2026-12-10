// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "WInventoryUIBridge.generated.h"

class UWInventoryComponent;
class UWInventoryWidget;
class UWMenuHost;
class UWMenuWidget;

/** 로컬 Pawn의 Items 구독과 값/요청 변환만 맡는다. 공용 메뉴 호스트에 게임 규칙을 넣지 않는다. */
UCLASS()
class PROJECTW_API UWInventoryUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UWInventoryUIBridge();
	void Initialize(APlayerController* OwnerController, UWMenuHost* Host);
	void Shutdown();
	void ToggleInventory();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void HandleOpened(FName ScreenId, UWMenuWidget* Menu);
	void HandleClosed();
	void RefreshSnapshot();
	void RequestCraft(const struct FWRuneCraftingRequest& Request);
	void RequestSettle();

	UFUNCTION()
	void RequestMove(const FWItemMoveRequest& Request);

	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	TWeakObjectPtr<UWInventoryComponent> Source;
	TWeakObjectPtr<UWInventoryWidget> Screen;
	FDelegateHandle ChangeHandle;
	TWeakObjectPtr<class UWPlayerProgression> Progression;
	TWeakObjectPtr<class UWSkillComponent> Skills;
};
