// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSpellVariantUIBridge.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"
#include "ProjectW/Actors/WorldObjects/WSpellVariantPickup.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "ProjectW/UI/Loadout/WSpellPresentation.h"

void UWSpellVariantUIBridge::Initialize(APlayerController* OwnerController, UWMenuHost* Host)
{
	Shutdown();
	if (!IsValid(OwnerController) || !OwnerController->IsLocalController() || !Host)
		return;
	Controller = OwnerController;
	MenuHost = Host;
	Host->OnOpened.AddUObject(this, &ThisClass::Opened);
	Host->OnClosed.AddUObject(this, &ThisClass::Closed);
	OwnerController->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::PawnChanged);
	PawnChanged(nullptr, OwnerController->GetPawn());
}

void UWSpellVariantUIBridge::PawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (bOwnsMenu && MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (Session.IsValid())
	{
		Session->OnChanged.RemoveAll(this);
		Session->Close();
	}
	Session = IsValid(NewPawn) && NewPawn->GetWorld() == GetWorld() ? NewPawn->FindComponentByClass<UWMissionVariantComponent>() : nullptr;
	if (Session.IsValid())
	{
		Session->OnChanged.AddUObject(this, &ThisClass::SelectionChanged);
		SelectionChanged();
	}
}

void UWSpellVariantUIBridge::SelectionChanged()
{
	if (!MenuHost.IsValid())
		return;
	const auto* Reward = Session.IsValid() ? Session->GetOpenReward() : nullptr;
	if (!Reward)
	{
		if (bOwnsMenu)
			MenuHost->CloseMenu();
		return;
	}
	// 다른 메뉴의 닫기 콜백이 이번 선택 연결을 지우지 않게 개방 경계를 보호한다.
	{
		TGuardValue<bool> Guard(bOpening, true);
		PresentedReward = Reward->GetRewardId();
		bOwnsMenu = true;
		MenuHost->OpenMenu(Session->IsUpgradeReward() ? TEXT("Mission.SpellUpgrade") : TEXT("Mission.SpellVariant"), UWRuneRewardWidget::StaticClass());
	}
	if (!MenuHost->IsOpenOrLoading())
		Closed();
}

void UWSpellVariantUIBridge::Opened(FName ScreenId, UWMenuWidget* Menu)
{
	if (ScreenId != TEXT("Mission.SpellVariant") && ScreenId != TEXT("Mission.SpellUpgrade"))
		return;
	const auto* Reward = Session.IsValid() ? Session->GetOpenReward() : nullptr;
	if (!Reward || Reward->GetRewardId() != PresentedReward || !Controller.IsValid() ||
		!Reward->CanInteract(Controller->GetPawn()))
	{
		MenuHost->CloseMenu();
		return;
	}
	Screen = Cast<UWRuneRewardWidget>(Menu);
	if (!Screen.IsValid())
		return;
	TArray<FWRuneRewardCardView> Cards;
	for (FName Id : Session->GetCandidates())
	{
		FWSpellVariantDefinition Display;
		const auto* Definition = &Display;
		if (!Session->GetDisplay(Id, Display))
			continue;
		FWRuneRewardCardView Card;
		Card.RuneId = Id;
		Card.Name = Definition->DisplayName;
		Card.Description = Definition->Description;
		Card.Conditions = Definition->TargetDisplayName;
		Card.Effects = Definition->EffectDescription;
		Card.CompatibleSkills = Definition->InputDescription;
		Card.Icon = WSpellPresentation::IconForAbility(Definition->BaseAbilityId);
		Card.EnhancementStage = Session->IsUpgradeReward() ? 2 : 1;
		Cards.Add(MoveTemp(Card));
	}
	Screen->OnChosen.AddUObject(this, &ThisClass::Choose);
	Screen->ApplyCards(Cards);
}

void UWSpellVariantUIBridge::Closed()
{
	if (bOpening)
		return;
	if (Screen.IsValid())
		Screen->OnChosen.RemoveAll(this);
	Screen.Reset();
	PresentedReward.Invalidate();
	const bool bWasOurs = bOwnsMenu;
	bOwnsMenu = false;
	if (bWasOurs && Session.IsValid())
		Session->Close();
}

void UWSpellVariantUIBridge::Choose(FName VariantId)
{
	if (!Session.IsValid() || !Screen.IsValid() || !Controller.IsValid() || Session->GetOwner() != Controller->GetPawn())
		return;
	if (!Session->TryChoose(PresentedReward, VariantId) && MenuHost.IsValid())
		MenuHost->CloseMenu();
}

void UWSpellVariantUIBridge::Shutdown()
{
	if (bOwnsMenu && MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (MenuHost.IsValid())
	{
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::PawnChanged);
	PawnChanged(nullptr, nullptr);
	Closed();
	Controller.Reset();
	MenuHost.Reset();
}

void UWSpellVariantUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
