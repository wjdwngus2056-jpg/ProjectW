// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCircleMenuWidget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Input/WHotbarInputComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"

TArray<FName> WSkillDropTargets(APlayerController* Controller, const FWLearnedSkillDrag& Drag)
{
	TArray<FName> Result;
	const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
	const auto* Profile = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (!Profile || !Controller->GetPawn())
		return Result;
	for (const auto& Entry : Profile->GetLoadoutRules().GetCircles())
		if (Profile->CanPlaceSkill(Drag, Entry.Value.SkillSlotId, false) == EWProgressionResult::Accepted)
			Result.Add(Entry.Value.SkillSlotId);
	for (const auto& Entry : Profile->GetLoadoutRules().GetHotbar())
		if (Profile->CanPlaceSkill(Drag, Entry.Key, true) == EWProgressionResult::Accepted)
			Result.Add(Entry.Key);
	return Result;
}

FWCircleLoadoutView WBuildCircleLoadoutView(APlayerController* Controller)
{
	FWCircleLoadoutView View;
	const APawn* Pawn = Controller ? Controller->GetPawn().Get() : nullptr;
	const auto* Inventory = Pawn ? Pawn->FindComponentByClass<UWInventoryComponent>() : nullptr;
	if (Inventory)
		View.Inventory = Inventory->GetSnapshot();
	const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
	const auto* Profile = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (!Profile || !Profile->IsReady())
		return View;
	const auto* Skills = Pawn ? Pawn->FindComponentByClass<UWSkillComponent>() : nullptr;
	const auto* Input = Pawn ? Pawn->FindComponentByClass<UWHotbarInputComponent>() : nullptr;
	const auto Benefits = Profile->GetBenefits();
	auto Fill = [&](FWCircleSkillView& Slot, FName NodeId)
	{
		Slot.Drag.OwnerId = Profile->GetOwnerId();
		Slot.Drag.Revision = Profile->GetRevision();
		Slot.Drag.NodeId = NodeId;
		const auto* Node = Profile->GetRules().GetNodes().Find(NodeId);
		const auto* Class = Benefits.AbilitiesByNode.Find(NodeId);
		const auto* Ability = Class && Skills ? Skills->FindAbility(Class->GetDefaultObject()->GetAbilityId()) : nullptr;
		Slot.bAvailable = Ability && Ability->GetClass() == *Class;
		if (Class && Class->GetDefaultObject())
		{
			const auto* Definition = Class->GetDefaultObject();
			Slot.AbilityId = Definition->GetAbilityId();
			Slot.TagText = WEnhancementPresentation::Tags(Definition->GetAbilityTags());
			Slot.Tooltip = WEnhancementPresentation::SkillTooltip(*Definition, Node ? Node->Description : FText::GetEmpty());
		}
		const FString Name = Node ? Node->DisplayName.ToString() : TEXT("비어 있음");
		Slot.Label = FText::FromString(Slot.Label.ToString() + TEXT("\n") + Name +
			(Slot.bHotbar && Node && !Slot.bAvailable ? TEXT(" · 미장착") : TEXT("")));
		Slot.EligibleTargets = WSkillDropTargets(Controller, Slot.Drag);
	};
	for (FName Id : Profile->GetLoadoutRules().OrderedCircles())
	{
		const auto& Circle = Profile->GetLoadoutRules().GetCircles()[Id];
		FWCircleSkillView Slot;
		Slot.TargetId = Circle.SkillSlotId;
		Slot.CircleId = Id;
		Slot.Label = FText::FromString(Circle.DisplayName.ToString() + TEXT(" · 스킬") + (Circle.bInitiallyUnlocked ? TEXT("") : TEXT(" · 잠김")));
		Fill(Slot, Profile->GetState().CircleNodes.FindRef(Id));
		View.Skills.Add(Slot);
	}
	for (FName Id : Profile->GetLoadoutRules().OrderedHotbar())
	{
		FWCircleSkillView Slot;
		Slot.TargetId = Id;
		Slot.bHotbar = true;
		Slot.Key = Input ? Input->GetKey(Id) : FKey();
		Slot.Label = Profile->GetLoadoutRules().GetHotbar()[Id].DisplayName;
		Fill(Slot, Profile->GetState().HotbarNodes.FindRef(Id));
		View.Hotbar.Add(Slot);
	}
	return View;
}
