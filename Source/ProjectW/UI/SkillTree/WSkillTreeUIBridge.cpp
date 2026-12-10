// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeUIBridge.h"
#include "WSkillTreeWidget.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/AbilitySystem/Input/WHotbarInputComponent.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"

namespace
{
	FText RequestText(EWProgressionResult Result)
	{
		switch (Result)
		{
		case EWProgressionResult::Accepted: return FText::FromString(TEXT("진행을 저장했습니다."));
		case EWProgressionResult::AlreadyLearned: return FText::FromString(TEXT("이미 습득한 노드입니다."));
		case EWProgressionResult::MissingPrerequisite: return FText::FromString(TEXT("선행 노드를 먼저 습득하세요."));
		case EWProgressionResult::InsufficientCurrency: return FText::FromString(TEXT("임무 보상 재화가 부족합니다."));
		case EWProgressionResult::SaveFailed: return FText::FromString(TEXT("저장에 실패했습니다. 진행을 변경하지 않았습니다."));
		case EWProgressionResult::WrongSlot: return FText::FromString(TEXT("해금된 서클의 스킬 자리에 놓으세요. 단축바에는 장착한 스킬만 배정할 수 있습니다."));
		case EWProgressionResult::NotLearned: return FText::FromString(TEXT("먼저 스킬을 습득하세요. 패시브는 슬롯 장착 없이 적용됩니다."));
		case EWProgressionResult::StaleRequest: return FText::FromString(TEXT("끌기 이후 진행 상태가 바뀌었습니다. 스킬을 다시 끌어 주세요."));
		default: return FText::FromString(TEXT("현재 요청을 처리할 수 없습니다. 정의와 진행 상태를 확인하세요."));
		}
	}
}

UWSkillTreeUIBridge::UWSkillTreeUIBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWSkillTreeUIBridge::Initialize(APlayerController* OwnerController, UWMenuHost* Host)
{
	Shutdown();
	if (!IsValid(OwnerController) || !OwnerController->IsLocalController() || OwnerController->GetWorld() != GetWorld() || !Host)
		return;
	Controller = OwnerController;
	MenuHost = Host;
	Host->OnOpened.AddUObject(this, &ThisClass::HandleOpened);
	Host->OnClosed.AddUObject(this, &ThisClass::HandleClosed);
	OwnerController->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::HandlePawnChanged);
	ULocalPlayer* Player = OwnerController->GetLocalPlayer();
	Progression = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (Progression.IsValid())
		ChangeHandle = Progression->OnChanged.AddUObject(this, &ThisClass::Refresh);
}

void UWSkillTreeUIBridge::ToggleSkillTree()
{
	if (!MenuHost.IsValid() || !Controller.IsValid() || !Controller->GetPawn())
		return;
	if (MenuHost->IsOpenOrLoading())
	{
		MenuHost->CloseMenu();
		return;
	}
	const auto* Mission = GetWorld()->GetGameState<AWMissionGameState>();
	const auto* Health = Controller->GetPawn()->FindComponentByClass<UWHealthComponent>();
	if ((Health && Health->IsDead()) || (Mission && (Mission->HasResult() ||
		(Mission->GetPhase() != EWMissionPhase::InProgress && !Mission->IsExtractionAvailable()))))
		return;
	MenuHost->OpenMenu(TEXT("Progression.SkillTree"), UWSkillTreeWidget::StaticClass());
}

void UWSkillTreeUIBridge::HandleOpened(FName ScreenId, UWMenuWidget* Menu)
{
	if (ScreenId != TEXT("Progression.SkillTree"))
		return;
	Widget = Cast<UWSkillTreeWidget>(Menu);
	if (Widget.IsValid())
	{
		Widget->OnPurchaseRequested.AddUObject(this, &ThisClass::Purchase);
		Widget->OnPlaceRequested.AddUObject(this, &ThisClass::Place);
		Widget->OnKeyRequested.AddUObject(this, &ThisClass::SetKey);
		if (const APawn* Pawn = Controller->GetPawn())
		{
			Inventory = Pawn->FindComponentByClass<UWInventoryComponent>();
			Skills = Pawn->FindComponentByClass<UWSkillComponent>();
			HotbarInput = Pawn->FindComponentByClass<UWHotbarInputComponent>();
			if (Inventory.IsValid())
				Inventory->OnChanged.AddUObject(this, &ThisClass::Refresh);
			if (Skills.IsValid())
				Skills->OnLoadoutChanged.AddUObject(this, &ThisClass::Refresh);
			if (HotbarInput.IsValid())
				HotbarInput->OnChanged.AddUObject(this, &ThisClass::Refresh);
		}
	}
	Refresh();
}

void UWSkillTreeUIBridge::HandleClosed()
{
	if (Widget.IsValid())
	{
		Widget->OnPurchaseRequested.RemoveAll(this);
		Widget->OnPlaceRequested.RemoveAll(this);
		Widget->OnKeyRequested.RemoveAll(this);
	}
	if (Inventory.IsValid())
		Inventory->OnChanged.RemoveAll(this);
	if (Skills.IsValid())
		Skills->OnLoadoutChanged.RemoveAll(this);
	if (HotbarInput.IsValid())
		HotbarInput->OnChanged.RemoveAll(this);
	Inventory.Reset();
	Skills.Reset();
	HotbarInput.Reset();
	Widget.Reset();
	RequestStatus = FText::GetEmpty();
}

void UWSkillTreeUIBridge::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (MenuHost.IsValid())
		MenuHost->CloseMenu();
}

void UWSkillTreeUIBridge::Shutdown()
{
	if (MenuHost.IsValid())
	{
		MenuHost->CloseMenu();
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	HandleClosed();
	if (Progression.IsValid())
		Progression->OnChanged.Remove(ChangeHandle);
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	ChangeHandle.Reset();
	Progression.Reset();
	Controller.Reset();
	MenuHost.Reset();
}

void UWSkillTreeUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}

void UWSkillTreeUIBridge::Refresh()
{
	if (!Widget.IsValid())
		return;
	FWSkillTreeView View;
	View.bReady = Progression.IsValid() && Progression->IsReady();
	View.Status = RequestStatus.IsEmpty() ? FText::FromString(TEXT("습득한 액티브 → 왼쪽 서클 스킬 자리 · 장착한 스킬 → 단축바 · 키 버튼으로 조작 변경")) : RequestStatus;
	if (Progression.IsValid())
	{
		View.Currency = Progression->GetState().Currency;
		if (!View.bReady)
			View.Status = FText::FromString(Progression->GetError());
		const auto Benefits = Progression->GetBenefits();
		for (const auto& Entry : Progression->GetRules().GetNodes())
		{
			FWSkillTreeNodeView Node;
			Node.NodeId = Entry.Key;
			Node.Branch = Entry.Value.Branch;
			Node.DisplayName = Entry.Value.DisplayName;
			Node.Description = Entry.Value.bImplemented ? Entry.Value.Description : FText::FromString(
				Entry.Value.Description.ToString() + TEXT("\n\n") + Entry.Value.UnavailableReason.ToString());
			Node.Cost = Entry.Value.Cost;
			Node.Position = Entry.Value.Position;
			Node.Prerequisites = Entry.Value.Prerequisites;
			Node.bDevelopmentSample = Entry.Value.bDevelopmentSample;
			Node.bActive = Benefits.AbilitiesByNode.Contains(Entry.Key) || Cast<UWLearnAbilityEffect>(Entry.Value.Effect.Get()) != nullptr;
			Node.Drag.OwnerId = Progression->GetOwnerId();
			Node.Drag.Revision = Progression->GetRevision();
			Node.Drag.NodeId = Entry.Key;
			if (const auto* Unlock = Cast<UWLearnAbilityEffect>(Entry.Value.Effect.Get()); Unlock && Unlock->AbilityClass)
			{
				Node.AllowedSlot = Unlock->AbilityClass.GetDefaultObject()->GetAllowedSlot();
				Node.TagText = WEnhancementPresentation::Tags(Unlock->AbilityClass.GetDefaultObject()->GetAbilityTags());
				Node.Description = WEnhancementPresentation::SkillTooltip(*Unlock->AbilityClass.GetDefaultObject(), Node.Description);
			}
			Node.bEquipped = Progression->GetState().CircleNodes.FindKey(Entry.Key) != nullptr;
			Node.EligibleTargets = WSkillDropTargets(Controller.Get(), Node.Drag);
			const auto Status = Progression->GetRules().CanPurchase(Progression->GetState(), Entry.Key);
			Node.State = Status == EWProgressionResult::AlreadyLearned ? EWSkillNodeDisplayState::Learned :
				(Status == EWProgressionResult::Accepted ? EWSkillNodeDisplayState::Affordable :
					(Status == EWProgressionResult::InsufficientCurrency ? EWSkillNodeDisplayState::InsufficientCurrency : EWSkillNodeDisplayState::Locked));
			View.Nodes.Add(Node);
		}
		View.Nodes.Sort([](const auto& A, const auto& B) { return A.NodeId.LexicalLess(B.NodeId); });
	}
	Widget->ApplyLoadout(WBuildCircleLoadoutView(Controller.Get()), true);
	Widget->ApplySnapshot(View);
}

void UWSkillTreeUIBridge::Purchase(FName NodeId)
{
	RequestStatus = RequestText(Progression.IsValid() ? Progression->TryPurchase(NodeId) : EWProgressionResult::Unavailable);
	Refresh();
}

void UWSkillTreeUIBridge::Place(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar)
{
	RequestStatus = RequestText(Progression.IsValid() && Widget.IsValid() ?
		Progression->TryPlaceSkill(Request, Target, bHotbar) : EWProgressionResult::Unavailable);
	Refresh();
}

void UWSkillTreeUIBridge::SetKey(FName Target, FKey Key)
{
	if (HotbarInput.IsValid())
		HotbarInput->TrySetKey(Target, Key, RequestStatus);
	Refresh();
}
