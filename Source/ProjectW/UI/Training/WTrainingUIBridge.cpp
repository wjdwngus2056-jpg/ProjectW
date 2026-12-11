// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTrainingUIBridge.h"
#include "WTrainingWidget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/FireStation/Training/WTrainingNpc.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/UI/Screens/WMenuHost.h"

namespace
{
	FText BenefitsText(const FWSkillTreeBenefits& Value)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Speed"), FText::AsNumber(Value.RescueSpeedBonus * 100));
		Args.Add(TEXT("Seconds"), FText::AsNumber(Value.RescueSpeedSeconds));
		Args.Add(TEXT("Currency"), FText::AsNumber(Value.CurrencyBonusBasisPoints / 100.0));
		return FText::Format(WTrainingText(TEXT("Benefits")), Args);
	}
}

void UWTrainingUIBridge::Initialize(APlayerController* Owner, UWMenuHost* Host)
{
	Shutdown();
	if (!IsValid(Owner) || !Owner->IsLocalController() || Owner->GetWorld() != GetWorld() || !Host)
		return;
	Controller = Owner;
	MenuHost = Host;
	Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	if (Station.IsValid())
		Station->OnTrainingRequested.AddUObject(this, &ThisClass::Open);
	Host->OnOpened.AddUObject(this, &ThisClass::Opened);
	Host->OnClosed.AddUObject(this, &ThisClass::Closed);
	Owner->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::PawnChanged);
}

void UWTrainingUIBridge::Open(APlayerController* Requester, AWTrainingNpc* Npc, FGuid Token)
{
	if (Requester != Controller.Get() || !MenuHost.IsValid() || !IsValid(Npc) || !Npc->IsTrainingSession(Requester, Token))
		return;
	MenuHost->CloseMenu();
	Source = Npc;
	SessionId = Token;
	Progression = Requester->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>();
	Progression->OnChanged.AddUObject(this, &ThisClass::Refresh);
	bOwnsMenu = true;
	GetWorld()->GetTimerManager().SetTimer(SessionTimer, this, &ThisClass::ValidateSession, 0.25f, true);
	MenuHost->OpenMenu(TEXT("Training.Passive"), UWTrainingWidget::StaticClass());
}

void UWTrainingUIBridge::Opened(FName Id, UWMenuWidget* Widget)
{
	if (Id != TEXT("Training.Passive") || !bOwnsMenu)
		return;
	ValidateSession();
	if (!bOwnsMenu)
		return;
	Screen = Cast<UWTrainingWidget>(Widget);
	if (Screen.IsValid())
	{
		Screen->OnTrainRequested.AddUObject(this, &ThisClass::Train);
		Refresh();
	}
}

void UWTrainingUIBridge::ValidateSession()
{
	// 비동기 메뉴 로드와 외부 이동·NPC 제거 후의 늦은 요청도 닫는다.
	if (bOwnsMenu && (!Source.IsValid() || !Source->IsTrainingSession(Controller.Get(), SessionId)))
		if (MenuHost.IsValid())
			MenuHost->CloseMenu();
}

void UWTrainingUIBridge::Refresh()
{
	if (!Screen.IsValid() || !Progression.IsValid() || !Source.IsValid())
		return;
	const auto* Npc = Progression->GetTrainingRules().Find(Source->NpcId);
	if (!Npc)
		return;
	FWTrainingView View;
	View.Name = Npc->DisplayName;
	View.Description = Npc->Description;
	View.Balance = FText::Format(WTrainingText(TEXT("Balance")), FText::AsNumber(Progression->GetState().Currency));
	const auto Current = Progression->GetBenefits();
	View.CurrentBenefits = FText::Format(WTrainingText(TEXT("Current")), BenefitsText(Current));
	for (FName Id : Npc->OfferedNodes)
	{
		const auto& Node = Progression->GetRules().GetNodes()[Id];
		FWTrainingNodeView Item;
		Item.Request.OwnerId = Progression->GetOwnerId();
		Item.Request.Revision = Progression->GetRevision();
		Item.Request.SessionId = SessionId;
		Item.Request.NpcId = Source->NpcId;
		Item.Request.NodeId = Id;
		Item.Name = Node.DisplayName;
		Item.Description = Node.Description;
		TArray<FText> Required;
		for (FName Prerequisite : Node.Prerequisites)
			Required.Add(Progression->GetRules().GetNodes()[Prerequisite].DisplayName);
		Item.CostAndPrerequisites = FText::Format(WTrainingText(TEXT("Cost")), FText::AsNumber(Node.Cost),
			Required.IsEmpty() ? WTrainingText(TEXT("None")) : FText::Join(WTrainingText(TEXT("Separator")), Required));
		const auto Result = Progression->CanTrain(Source.Get(), Item.Request);
		Item.bCanTrain = Result == EWProgressionResult::Accepted;
		Item.Status = Result == EWProgressionResult::Accepted ? WTrainingText(TEXT("Status.Ready")) :
			WTrainingText(TEXT("Result.") + StaticEnum<EWProgressionResult>()->GetNameStringByValue(static_cast<int64>(Result)));
		FWSkillTreeBenefits Added;
		Node.Effect.LoadSynchronous()->Accumulate(Id, Added);
		auto After = Progression->GetState();
		After.LearnedNodes.Add(Id);
		// 단계 효과는 추가분이며 시간은 최댓값이다. 이미 배운 노드는 가산하지 않는다.
		Item.Effects = FText::Format(WTrainingText(TEXT("Effects")), BenefitsText(Added),
			BenefitsText(Progression->GetRules().GetBenefits(After)));
		View.Nodes.Add(MoveTemp(Item));
	}
	Screen->Apply(View);
}

void UWTrainingUIBridge::Train(const FWTrainingRequest& Request)
{
	if (!bOwnsMenu || !Screen.IsValid() || !Progression.IsValid())
		return;
	const auto Result = Progression->TryTrain(Source.Get(), Request);
	Refresh();
	if (Screen.IsValid())
		Screen->ShowResult(WTrainingText(TEXT("Result.") + StaticEnum<EWProgressionResult>()->GetNameStringByValue(static_cast<int64>(Result))));
}

void UWTrainingUIBridge::PawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (bOwnsMenu && MenuHost.IsValid())
		MenuHost->CloseMenu();
}

void UWTrainingUIBridge::Closed()
{
	if (!bOwnsMenu)
		return;
	bOwnsMenu = false;
	GetWorld()->GetTimerManager().ClearTimer(SessionTimer);
	if (Source.IsValid())
		Source->EndTrainingSession(SessionId);
	if (Progression.IsValid())
		Progression->OnChanged.RemoveAll(this);
	if (Screen.IsValid())
		Screen->OnTrainRequested.RemoveAll(this);
	Source.Reset();
	Screen.Reset();
	Progression.Reset();
	SessionId.Invalidate();
}

void UWTrainingUIBridge::Shutdown()
{
	if (bOwnsMenu && MenuHost.IsValid())
		MenuHost->CloseMenu();
	Closed();
	if (MenuHost.IsValid())
	{
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	if (Station.IsValid())
		Station->OnTrainingRequested.RemoveAll(this);
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::PawnChanged);
	MenuHost.Reset();
	Station.Reset();
	Controller.Reset();
}

void UWTrainingUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
