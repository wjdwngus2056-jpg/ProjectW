// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneRewardUIBridge.h"
#include "ProjectW/UI/Inventory/WRuneCraftingWidget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/Items/Rewards/WRuneRewardSession.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeEffect.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"
#include "ProjectW/UI/Screens/WMenuHost.h"

TArray<FWRuneRewardCardView> WBuildRuneRewardCards(APawn* Player, const AWRuneRewardPickup& Reward)
{
	TArray<FWRuneRewardCardView> Cards;
	const auto* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const auto* Local = PC ? PC->GetLocalPlayer() : nullptr;
	const auto* Profile = Local ? Local->GetSubsystem<UWPlayerProgression>() : nullptr;
	const auto* Skills = Player ? Player->FindComponentByClass<UWSkillComponent>() : nullptr;
	for (FName Id : Reward.GetCandidates())
	{
		const auto* Definition = Reward.FindDefinition(Id);
		if (!Definition)
			continue;
		FWRuneRewardCardView View;
		View.RuneId = Id;
		View.Name = Definition->Item.DisplayName;
		View.Description = Definition->Item.Description;
		View.Icon = Definition->Item.Icon;
		if (Definition->bMaterial)
		{
			View.Rarity = WRuneCraftingText(TEXT("Material.Label"));
			View.Effects = WRuneCraftingText(TEXT("Material.Reward"));
			View.Conditions = WRuneCraftingText(TEXT("Material.Condition"));
			View.CompatibleSkills = WRuneCraftingText(TEXT("Material.Crafting"));
			Cards.Add(MoveTemp(View));
			continue;
		}
		View.Rarity = StaticEnum<EWRuneRarity>()->GetDisplayNameTextByValue(static_cast<int64>(Definition->Rarity));
		View.Conditions = WEnhancementPresentation::Query(Definition->TargetQuery);
		View.Effects = WEnhancementPresentation::Modifiers(Definition->Modifiers);
		TArray<FText> Compatible;
		if (Profile)
		{
			TArray<FName> Nodes;
			Profile->GetLoadoutRules().GetBasicSkills().GetKeys(Nodes);
			Nodes.Sort(FNameLexicalLess());
			for (FName NodeId : Nodes)
			{
				const auto& Node = Profile->GetLoadoutRules().GetBasicSkills()[NodeId];
				const auto Class = Node.AbilityClass.LoadSynchronous();
				const UWAbility* Ability = Node.bUsesCircle && Class ? Class->GetDefaultObject<UWAbility>() : nullptr;
				// 장착한 기본형에 미션 변주가 있으면 실제 실행의 태그·지원 수치로 호환 목록을 표시한다.
				if (Ability && Skills)
					if (const auto* Runtime = Skills->FindAbility(Ability->GetAbilityId()))
						Ability = Runtime;
				// 태그만 일치하는 미지원 술법을 적용 가능 목록에 넣지 않는다. 실제 장착과 같은 지원 판정을 쓴다.
				if (!Ability || Definition->TargetQuery.IsEmpty() || !Definition->TargetQuery.Matches(Ability->GetAbilityTags()) ||
					!Definition->Supports(Ability->GetSupportedStats(), Ability->GetSupportedModifierFeatures()))
					continue;
				const FName Circle = Skills ? Skills->FindCircleForAbility(Ability->GetAbilityId()) : NAME_None;
				const auto* CircleDefinition = Profile->GetLoadoutRules().GetCircles().Find(Circle);
				FFormatNamedArguments Args;
				Args.Add(TEXT("Skill"), Node.DisplayName);
				Args.Add(TEXT("Circle"), CircleDefinition ? CircleDefinition->DisplayName : FText::GetEmpty());
				const TCHAR* Key = CircleDefinition ? TEXT("Reward.Equipped") :
					TEXT("Reward.Unequipped");
				Compatible.Add(FText::Format(WEnhancementPresentation::Text(Key), Args));
			}
		}
		View.CompatibleSkills = Compatible.IsEmpty() ? WEnhancementPresentation::Text(TEXT("Reward.NoCompatible")) :
			FText::Join(FText::FromString(TEXT("\n")), Compatible);
		Cards.Add(MoveTemp(View));
	}
	return Cards;
}

void UWRuneRewardUIBridge::Initialize(APlayerController* OwnerController, UWMenuHost* Host)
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

void UWRuneRewardUIBridge::PawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (bOwnsMenu && MenuHost.IsValid())
		MenuHost->CloseMenu();
	if (Session.IsValid())
	{
		Session->OnChanged.RemoveAll(this);
		Session->Close();
	}
	Session = IsValid(NewPawn) && NewPawn->GetWorld() == GetWorld() ? NewPawn->FindComponentByClass<UWRuneRewardSession>() : nullptr;
	if (Session.IsValid())
	{
		Session->OnChanged.AddUObject(this, &ThisClass::SelectionChanged);
		SelectionChanged();
	}
}

void UWRuneRewardUIBridge::SelectionChanged()
{
	if (!MenuHost.IsValid())
		return;
	const auto* Reward = Session.IsValid() ? Session->GetReward() : nullptr;
	if (!Reward)
	{
		if (bOwnsMenu)
			MenuHost->CloseMenu();
		return;
	}
	// 다른 메뉴를 닫는 동기 콜백이 새 선택 세션까지 닫지 않도록 여는 경계만 보호한다.
	{
		TGuardValue<bool> OpeningGuard(bOpening, true);
		PresentedReward = Reward->GetRewardId();
		bOwnsMenu = true;
		const auto* First = Reward->GetCandidates().IsEmpty() ? nullptr : Reward->FindDefinition(Reward->GetCandidates()[0]);
		MenuHost->OpenMenu(First && First->bMaterial ? TEXT("Items.RawRuneReward") : TEXT("Items.RuneReward"), UWRuneRewardWidget::StaticClass());
	}
	if (!MenuHost->IsOpenOrLoading())
		Closed();
}

void UWRuneRewardUIBridge::Opened(FName ScreenId, UWMenuWidget* Menu)
{
	if (ScreenId != TEXT("Items.RuneReward") && ScreenId != TEXT("Items.RawRuneReward"))
		return;
	auto* Reward = Session.IsValid() ? Session->GetReward() : nullptr;
	if (!Reward || !Controller.IsValid() || Reward->GetRewardId() != PresentedReward || !Reward->CanInteract(Controller->GetPawn()))
	{
		MenuHost->CloseMenu();
		return;
	}
	Screen = Cast<UWRuneRewardWidget>(Menu);
	if (Screen.IsValid())
	{
		Screen->OnChosen.AddUObject(this, &ThisClass::Choose);
		Screen->ApplyCards(WBuildRuneRewardCards(Controller->GetPawn(), *Reward));
	}
}

void UWRuneRewardUIBridge::Closed()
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

void UWRuneRewardUIBridge::Choose(FName RuneId)
{
	auto* Reward = Session.IsValid() ? Session->GetReward() : nullptr;
	if (!Reward || !Screen.IsValid() || !Controller.IsValid() || Session->GetOwner() != Controller->GetPawn())
		return;
	const auto Result = Reward->TryClaim(Session.Get(), PresentedReward, RuneId);
	if (Result == EWRuneClaimResult::InventoryFull && Screen.IsValid())
		Screen->ShowInventoryFull();
	else if (Result == EWRuneClaimResult::Unavailable && MenuHost.IsValid())
		MenuHost->CloseMenu();
}

void UWRuneRewardUIBridge::Shutdown()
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

void UWRuneRewardUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
