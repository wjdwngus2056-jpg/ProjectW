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
#include "ProjectW/UI/Loadout/WSpellPresentation.h"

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
		const auto* Node = Profile->GetLoadoutRules().GetBasicSkills().Find(NodeId);
		const auto* Class = Benefits.AbilitiesByNode.Find(NodeId);
		const auto* Ability = Class && Skills ? Skills->FindAbility(Class->GetDefaultObject()->GetAbilityId()) : nullptr;
		// 미션 변주는 기본형 ID의 실행만 바꾸므로 클래스가 달라도 장착 상태와 입력 배정은 유지된다.
		Slot.bAvailable = Ability != nullptr;
		if (Class && Class->GetDefaultObject())
		{
			const auto* Definition = Ability ? Ability : Class->GetDefaultObject();
			Slot.AbilityId = Definition->GetAbilityId();
			Slot.TagText = WEnhancementPresentation::Tags(Definition->GetAbilityTags());
			Slot.Tooltip = Node ? FText::FromString(Node->DisplayName.ToString() + TEXT("\n") + Node->Description.ToString()) : FText::GetEmpty();
		}
		Slot.Name = Node ? Node->DisplayName : FText::GetEmpty();
		Slot.Icon = Node ? Node->Icon : TSoftObjectPtr<UTexture2D>();
		Slot.EnhancementStage = Node ? WSpellPresentation::Stage(*Node, Skills) : 0;
		const FString Name = Slot.Name.ToString();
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
