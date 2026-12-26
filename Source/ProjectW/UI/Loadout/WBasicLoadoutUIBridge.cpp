// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WBasicLoadoutUIBridge.h"
#include "WSpellPresentation.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Input/WHotbarInputComponent.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"
#include "ProjectW/UI/Screens/WMenuHost.h"

void UWBasicLoadoutUIBridge::Initialize(APlayerController* Owner, UWMenuHost* Host)
{
	Shutdown();
	if (!Owner || !Owner->IsLocalController() || !Host)
		return;
	Controller = Owner;
	MenuHost = Host;
	Progression = Owner->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>();
	Host->OnOpened.AddUObject(this, &ThisClass::Opened);
	Host->OnClosed.AddUObject(this, &ThisClass::Closed);
	Owner->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::PawnChanged);
	if (Progression.IsValid())
		Progression->OnChanged.AddUObject(this, &ThisClass::Refresh);
	PawnChanged(nullptr, Owner->GetPawn());
}

void UWBasicLoadoutUIBridge::PawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (Screen.IsValid() && MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (Skills.IsValid())
	{
		Skills->OnLoadoutChanged.RemoveAll(this);
		Skills->OnMissionSpellEnhanced.RemoveAll(this);
	}
	if (Inventory.IsValid())
		Inventory->OnChanged.RemoveAll(this);
	Skills = NewPawn ? NewPawn->FindComponentByClass<UWSkillComponent>() : nullptr;
	Inventory = NewPawn ? NewPawn->FindComponentByClass<UWInventoryComponent>() : nullptr;
	if (Skills.IsValid())
	{
		Skills->OnLoadoutChanged.AddUObject(this, &ThisClass::Refresh);
		Skills->OnMissionSpellEnhanced.AddWeakLambda(this, [this](FName) { Refresh(); });
	}
	if (Inventory.IsValid())
		Inventory->OnChanged.AddUObject(this, &ThisClass::Refresh);
}

void UWBasicLoadoutUIBridge::ToggleLoadout()
{
	if (!MenuHost.IsValid() || !Controller.IsValid() || !Progression.IsValid() || !Progression->IsReady())
		return;
	if (MenuHost->IsOpenOrLoading())
		MenuHost->CloseMenu();
	else
		MenuHost->OpenMenu(TEXT("Loadout.Basic"), UWBasicLoadoutWidget::StaticClass());
}

void UWBasicLoadoutUIBridge::Opened(FName Id, UWMenuWidget* Menu)
{
	if (Id != TEXT("Loadout.Basic"))
		return;
	Screen = Cast<UWBasicLoadoutWidget>(Menu);
	if (Screen.IsValid())
	{
		Screen->OnSlotRequested.AddUObject(this, &ThisClass::SelectSlot);
		Screen->OnBasicRequested.AddUObject(this, &ThisClass::Choose);
		Refresh();
	}
}

void UWBasicLoadoutUIBridge::Closed()
{
	if (Screen.IsValid())
	{
		Screen->OnSlotRequested.RemoveAll(this);
		Screen->OnBasicRequested.RemoveAll(this);
	}
	Screen.Reset();
	SelectedTarget = NAME_None;
	Result = FText::GetEmpty();
}

void UWBasicLoadoutUIBridge::SelectSlot(FName Target)
{
	SelectedTarget = Target;
	Result = FText::GetEmpty();
	Refresh();
}

void UWBasicLoadoutUIBridge::Refresh()
{
	if (!Screen.IsValid() || !Progression.IsValid() || !Controller.IsValid())
		return;
	const auto& Rules = Progression->GetLoadoutRules();
	const auto& State = Progression->GetState();
	const auto* Input = Controller->GetPawn() ? Controller->GetPawn()->FindComponentByClass<UWHotbarInputComponent>() : nullptr;
	const bool bEditable = Progression->CanEditLoadout();
	FWBasicLoadoutView View;
	// 미션에서는 슬롯을 눌러도 확정 구성을 읽고 해당 요약만 강조한다.
	View.bPickerOpen = bEditable && !SelectedTarget.IsNone();
	View.TargetId = View.bPickerOpen ? SelectedTarget : NAME_None;
	View.Guidance = bEditable ? FText::GetEmpty() : WUITheme::Text(TEXT("Loadout.Locked"));
	View.Result = Result;
	PresentedRevision = Progression->GetRevision();
	auto KeyText = [&](FName Role)
	{
		return WUITheme::KeyLabel(Input ? Input->GetKey(Role) : Rules.GetHotbar().FindChecked(Role).DefaultKey);
	};
	auto Fill = [&](FWBasicSlotView& Slot, FName Id)
	{
		const auto* Basic = Rules.GetBasicSkills().Find(Id);
		Slot.Name = Basic ? Basic->DisplayName : WUITheme::Text(TEXT("Spell.EmptySlot"));
		Slot.Tooltip = Basic ? Basic->Description : FText::GetEmpty();
		if (Basic)
		{
			Slot.Key = KeyText(Basic->HotbarSlotId);
			Slot.Icon = Basic->Icon;
			Slot.EnhancementStage = WSpellPresentation::Stage(*Basic, Skills.Get());
		}
	};
	for (FName Id : Rules.OrderedCircles())
	{
		const auto& Circle = Rules.GetCircles()[Id];
		FWBasicSlotView Slot;
		Slot.WidgetName = FName(*FString::Printf(TEXT("Circle%dSlot"), Circle.DisplayOrder));
		Slot.RequestId = Circle.SkillSlotId;
		Slot.CircleId = Id;
		Fill(Slot, State.CircleNodes.FindRef(Id));
		Slot.bSelected = SelectedTarget == Slot.RequestId;
		View.Slots.Add(Slot);
		if (const auto* Basic = Rules.GetBasicSkills().Find(State.CircleNodes.FindRef(Id)))
		{
			FWBasicSlotView Summary = Slot;
			Summary.Detail = WSpellPresentation::Summary(*Basic, Skills.Get());
			View.Summaries.Add(MoveTemp(Summary));
		}
		if (SelectedTarget == Circle.SkillSlotId)
			View.PickerTitle = Circle.DisplayName;
	}
	FWBasicSlotView Scout;
	Scout.WidgetName = TEXT("ScoutSlot");
	Scout.RequestId = TEXT("Hotbar.5");
	Fill(Scout, State.HotbarNodes.FindRef(Scout.RequestId));
	Scout.bSelected = SelectedTarget == Scout.RequestId;
	View.Slots.Add(Scout);
	if (const auto* Basic = Rules.GetBasicSkills().Find(State.HotbarNodes.FindRef(Scout.RequestId)))
	{
		FWBasicSlotView Summary = Scout;
		Summary.Detail = WSpellPresentation::Summary(*Basic, Skills.Get());
		View.Summaries.Add(MoveTemp(Summary));
	}
	if (Inventory.IsValid())
		for (const auto& Socket : Inventory->GetSnapshot().Slots)
			if (!Socket.bStorage && !Socket.CircleId.IsNone())
				View.RuneSockets.Add(Socket);
	const bool bScout = SelectedTarget == Scout.RequestId;
	if (bScout)
		View.PickerTitle = Rules.GetHotbar().FindChecked(Scout.RequestId).DisplayName;
	for (FName Id : Rules.OrderedBasics())
	{
		const auto& Basic = Rules.GetBasicSkills()[Id];
		if (!Basic.AllowedCharacterTypes.IsEmpty() || Basic.bUsesCircle == bScout)
			continue;
		FWBasicSlotView Candidate;
		Fill(Candidate, Id);
		Candidate.RequestId = Id;
		Candidate.bEnabled = bEditable;
		Candidate.Detail = Basic.Description;
		// 후보 표시는 현재 저장된 구성을 읽는다. 선택만으로 장착·맞바꾸기를 예측하지 않는다.
		for (FName CircleId : Rules.OrderedCircles())
		{
			if (State.CircleNodes.FindRef(CircleId) == Id)
			{
				const auto& EquippedCircle = Rules.GetCircles()[CircleId];
				Candidate.bEquipped = true;
				Candidate.EquippedLabel = EquippedCircle.SkillSlotId == SelectedTarget ?
					WUITheme::Text(TEXT("Loadout.EquippedHere")) :
					FText::Format(WUITheme::Text(TEXT("Loadout.EquippedAt")), EquippedCircle.DisplayName);
				break;
			}
		}
		if (bScout && State.HotbarNodes.FindRef(Scout.RequestId) == Id)
		{
			Candidate.bEquipped = true;
			Candidate.EquippedLabel = WUITheme::Text(TEXT("Loadout.EquippedHere"));
		}
		View.Candidates.Add(Candidate);
	}
	Screen->Apply(View);
}

void UWBasicLoadoutUIBridge::Choose(FName Target, FName BasicId)
{
	if (!Screen.IsValid() || !Progression.IsValid() || !Controller.IsValid() || !Skills.IsValid() ||
		Controller->GetPawn() != Skills->GetOwner() || Target != SelectedTarget)
		return;
	const auto Status = Progression->TryChooseBasic(Progression->GetOwnerId(), PresentedRevision, BasicId, Target);
	Result = WEnhancementPresentation::Text(TEXT("Loadout.Result.") + StaticEnum<EWProgressionResult>()->GetNameStringByValue(static_cast<int64>(Status)));
	if (Status == EWProgressionResult::Accepted)
		SelectedTarget = NAME_None;
	Refresh();
}

void UWBasicLoadoutUIBridge::Shutdown()
{
	if (Screen.IsValid() && MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (MenuHost.IsValid())
	{
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::PawnChanged);
	if (Progression.IsValid())
		Progression->OnChanged.RemoveAll(this);
	if (Skills.IsValid())
	{
		Skills->OnLoadoutChanged.RemoveAll(this);
		Skills->OnMissionSpellEnhanced.RemoveAll(this);
	}
	if (Inventory.IsValid())
		Inventory->OnChanged.RemoveAll(this);
	Closed();
	Skills.Reset();
	Inventory.Reset();
	Progression.Reset();
	Controller.Reset();
	MenuHost.Reset();
}

void UWBasicLoadoutUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
