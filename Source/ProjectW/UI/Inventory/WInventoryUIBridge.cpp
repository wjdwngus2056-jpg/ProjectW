// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WInventoryUIBridge.h"

#include "WInventoryWidget.h"
#include "WRuneCraftingWidget.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/UI/Screens/WMenuHost.h"

UWInventoryUIBridge::UWInventoryUIBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWInventoryUIBridge::Initialize(APlayerController* OwnerController, UWMenuHost* Host)
{
	Shutdown();
	if (!IsValid(OwnerController) || !OwnerController->IsLocalController() || OwnerController->GetWorld() != GetWorld() || !Host)
		return;
	Controller = OwnerController;
	MenuHost = Host;
	Host->OnOpened.AddUObject(this, &ThisClass::HandleOpened);
	Host->OnClosed.AddUObject(this, &ThisClass::HandleClosed);
	OwnerController->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::HandlePawnChanged);
	HandlePawnChanged(nullptr, OwnerController->GetPawn());
}

void UWInventoryUIBridge::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (Source.IsValid())
		Source->OnChanged.Remove(ChangeHandle);
	Source = IsValid(NewPawn) && NewPawn->GetWorld() == GetWorld() ? NewPawn->FindComponentByClass<UWInventoryComponent>() : nullptr;
	if (Source.IsValid())
		ChangeHandle = Source->OnChanged.AddUObject(this, &ThisClass::RefreshSnapshot);
}

void UWInventoryUIBridge::ToggleInventory()
{
	if (!MenuHost.IsValid() || !Source.IsValid())
		return;
	if (MenuHost->IsOpenOrLoading())
	{
		MenuHost->CloseMenu();
		return;
	}
	const auto* Mission = GetWorld()->GetGameState<AWMissionGameState>();
	if (Mission && (Mission->HasResult() || (Mission->GetPhase() != EWMissionPhase::InProgress && !Mission->IsExtractionAvailable())))
		return;
	if (Source->GetSnapshot().bCanInteract)
		MenuHost->OpenMenu(TEXT("Items.Inventory"), UWInventoryWidget::StaticClass());
}

void UWInventoryUIBridge::HandleOpened(FName ScreenId, UWMenuWidget* Menu)
{
	if (ScreenId != TEXT("Items.Inventory"))
		return;
	Screen = Cast<UWInventoryWidget>(Menu);
	if (Screen.IsValid())
	{
		Screen->OnMoveRequested.AddDynamic(this, &ThisClass::RequestMove);
		if (auto* Panel = Screen->GetCraftingPanel())
		{
			Panel->OnCraftRequested.AddUObject(this, &ThisClass::RequestCraft);
			Panel->OnSettleRequested.AddUObject(this, &ThisClass::RequestSettle);
		}
		Progression = Controller->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>();
		Skills = Controller->GetPawn() ? Controller->GetPawn()->FindComponentByClass<UWSkillComponent>() : nullptr;
		if (Progression.IsValid())
			Progression->OnChanged.AddUObject(this, &ThisClass::RefreshSnapshot);
		if (Skills.IsValid())
		{
			Skills->OnLoadoutChanged.AddUObject(this, &ThisClass::RefreshSnapshot);
			Skills->OnMissionSpellEnhanced.AddWeakLambda(this, [this](FName) { RefreshSnapshot(); });
		}
		RefreshSnapshot();
	}
}

void UWInventoryUIBridge::HandleClosed()
{
	if (Screen.IsValid())
	{
		Screen->OnMoveRequested.RemoveAll(this);
		if (auto* Panel = Screen->GetCraftingPanel())
		{
			Panel->OnCraftRequested.RemoveAll(this);
			Panel->OnSettleRequested.RemoveAll(this);
		}
	}
	if (Progression.IsValid())
		Progression->OnChanged.RemoveAll(this);
	if (Skills.IsValid())
	{
		Skills->OnLoadoutChanged.RemoveAll(this);
		Skills->OnMissionSpellEnhanced.RemoveAll(this);
	}
	Progression.Reset();
	Skills.Reset();
	Screen.Reset();
}

void UWInventoryUIBridge::RefreshSnapshot()
{
	if (Screen.IsValid() && Source.IsValid())
	{
		Screen->ApplyLoadout(WBuildCircleLoadoutView(Controller.Get()), false);
		Screen->ApplySnapshot(Source->GetSnapshot());
		if (auto* Panel = Screen->GetCraftingPanel())
			Panel->Apply(WBuildRuneCraftingView(Controller.Get()));
	}
}

void UWInventoryUIBridge::RequestMove(const FWItemMoveRequest& Request)
{
	if (!Source.IsValid() || !Screen.IsValid() || !Controller.IsValid() ||
		Controller->GetPawn() != Source->GetOwner() || Source->GetWorld() != GetWorld())
		return;
	FText Reason;
	// 표시 스냅샷의 허용 여부를 신뢰하지 않고 현재 소유자에게 다시 판정을 요청한다.
	Source->TryMoveItem(Request, Reason);
	if (Screen.IsValid())
		Screen->ShowRequestResult(Reason);
}

void UWInventoryUIBridge::Shutdown()
{
	if (MenuHost.IsValid())
	{
		MenuHost->CloseMenu();
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	HandleClosed();
	if (Source.IsValid())
		Source->OnChanged.Remove(ChangeHandle);
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	Source.Reset();
	MenuHost.Reset();
	Controller.Reset();
}

void UWInventoryUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}

void UWInventoryUIBridge::RequestCraft(const FWRuneCraftingRequest& Request)
{
	if (!Progression.IsValid() || !Screen.IsValid() || !Source.IsValid() || !Controller.IsValid() ||
		Controller->GetPawn() != Source->GetOwner())
		return;
	const auto Result = Progression->TryCraftRune(Request.OwnerId, Request.Revision, Request.RecipeId);
	if (Screen.IsValid())
		if (auto* Panel = Screen->GetCraftingPanel())
			Panel->ShowResult(WRuneCraftingText(TEXT("Result.") + StaticEnum<EWProgressionResult>()->GetNameStringByValue(static_cast<int64>(Result))));
}

void UWInventoryUIBridge::RequestSettle()
{
	if (!Progression.IsValid() || !Screen.IsValid())
		return;
	const auto Result = Progression->TrySettleMaterials();
	RefreshSnapshot();
	if (Screen.IsValid())
		if (auto* Panel = Screen->GetCraftingPanel())
			Panel->ShowResult(WRuneCraftingText(TEXT("Result.") + StaticEnum<EWProgressionResult>()->GetNameStringByValue(static_cast<int64>(Result))));
}
