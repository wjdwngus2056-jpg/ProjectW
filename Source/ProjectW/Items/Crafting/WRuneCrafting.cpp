// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneCrafting.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/Items/Rewards/WRuneDropProfile.h"
#include "Internationalization/StringTable.h"
#include "ProjectW/Systems/Progression/WProgressionState.h"

bool FWRuneCraftingRules::Initialize(FString& Error)
{
	Recipes.Empty();
	Slots.Empty();
	UnlockedCircles.Empty();
	const auto* Items = GetDefault<UWItemSettings>();
	if (!Catalog.Load(*Items, Error))
		return false;
	const auto* SlotTable = Items->SlotTable.LoadSynchronous();
	const auto* CircleTable = Items->CircleTable.LoadSynchronous();
	const auto* RecipeTable = GetDefault<UWRuneCraftingSettings>()->RecipeTable.LoadSynchronous();
	if (!SlotTable || SlotTable->GetRowStruct() != FWItemSlotDefinition::StaticStruct() ||
		!CircleTable || CircleTable->GetRowStruct() != FWCircleDefinition::StaticStruct() ||
		!RecipeTable || RecipeTable->GetRowStruct() != FWRuneCraftingRecipe::StaticStruct())
	{
		Error = TEXT("Crafting/slot/circle table missing or wrong row type");
		return false;
	}
	for (FName Id : CircleTable->GetRowNames())
		if (CircleTable->FindRow<FWCircleDefinition>(Id, TEXT("Crafting circles"))->bInitiallyUnlocked)
			UnlockedCircles.Add(Id);
	for (FName Id : SlotTable->GetRowNames())
		Slots.Add(Id, *SlotTable->FindRow<FWItemSlotDefinition>(Id, TEXT("Crafting slots")));
	for (FName Id : RecipeTable->GetRowNames())
	{
		const auto& Row = *RecipeTable->FindRow<FWRuneCraftingRecipe>(Id, TEXT("Crafting recipes"));
		const auto* Material = Catalog.Find(Row.MaterialId);
		const auto* Result = Catalog.Find(Row.ResultRuneId);
		if (Id.IsNone() || Row.DisplayName.IsEmpty() || Row.MaterialCount <= 0 || !Material || !Material->bMaterial ||
			!Result || Result->bMaterial || Result->Modifiers.IsEmpty() || Result->Item.Lifetime != EWItemLifetime::Owner)
		{
			Error = TEXT("Invalid crafting recipe: ") + Id.ToString();
			return false;
		}
		Recipes.Add(Id, Row);
	}
	const auto& RouteRef = GetDefault<UWRuneCraftingSettings>()->RewardRouteTable;
	if (!RouteRef.IsNull())
	{
		const auto* Routes = RouteRef.LoadSynchronous();
		if (!Routes || Routes->GetRowStruct() != FWRuneRewardRoute::StaticStruct())
		{
			Error = TEXT("Material reward route table missing or wrong row type");
			return false;
		}
		TSet<FString> Sources;
		for (FName Id : Routes->GetRowNames())
		{
			const auto& Route = *Routes->FindRow<FWRuneRewardRoute>(Id, TEXT("Crafting route validation"));
			const auto* Table = Route.Profile.DataTable.Get();
			const auto* Profile = Table && Table->GetRowStruct() == FWRuneDropProfile::StaticStruct() ?
				Table->FindRow<FWRuneDropProfile>(Route.Profile.RowName, TEXT("Crafting reward validation"), false) : nullptr;
			const FString Source = Route.MissionId.ToString() + TEXT("/") + Route.SourceProfileId.ToString();
			if (Route.MissionId.IsNone() || Route.SourceProfileId.IsNone() || Sources.Contains(Source) ||
				!Profile || !Profile->PickupClass || Profile->MaterialCandidates.IsEmpty() ||
				Profile->MaterialCandidates.ContainsByPredicate([this](FName Material)
				{ const auto* Definition = Catalog.Find(Material); return !Definition || !Definition->bMaterial; }))
			{
				Error = TEXT("Invalid/duplicate material reward route: ") + Id.ToString();
				return false;
			}
			Sources.Add(Source);
		}
	}
	return true;
}

bool FWRuneCraftingRules::ValidateMaterials(const TMap<FName, int64>& Materials) const
{
	for (const auto& Entry : Materials)
	{
		const auto* Definition = Catalog.Find(Entry.Key);
		if (Entry.Value <= 0 || !Definition || !Definition->bMaterial)
			return false;
	}
	return true;
}

bool FWRuneCraftingRules::CanOccupy(FName DefinitionId, FName SlotId) const
{
	const auto* Definition = Catalog.Find(DefinitionId);
	const auto* Slot = Slots.Find(SlotId);
	return Definition && !Definition->bMaterial && Definition->Item.Lifetime == EWItemLifetime::Owner &&
		!Definition->Modifiers.IsEmpty() && Slot && !Slot->bInitiallyLocked &&
		(Slot->CircleId.IsNone() || UnlockedCircles.Contains(Slot->CircleId)) &&
		(Slot->bStorage || (!Slot->CircleId.IsNone() && Definition->Item.CompatibleSlotTypes.HasTagExact(Slot->SlotType) &&
			Definition->Item.ItemTags.HasAll(Slot->RequiredItemTags)));
}

bool FWRuneCraftingRules::Validate(const FWProgressionState& State, FString& Error) const
{
	if (!ValidateMaterials(State.RuneMaterials))
	{
		Error = TEXT("Invalid permanent material balance");
		return false;
	}
	for (const auto& Receipt : State.RewardReceipts)
		if (!ValidateMaterials(Receipt.Value.RecoveredMaterials))
		{
			Error = TEXT("Invalid recovered material receipt");
			return false;
		}
	TSet<FName> Occupied;
	for (const auto& Entry : State.PermanentRunes)
	{
		if (!Entry.Key.IsValid() || Occupied.Contains(Entry.Value.SlotId) || !CanOccupy(Entry.Value.DefinitionId, Entry.Value.SlotId))
		{
			// 누락된 정의/중복 위치를 조용히 삭제하지 않는다. 원본 저장은 그대로 둔다.
			Error = TEXT("Invalid permanent rune ownership or slot");
			return false;
		}
		Occupied.Add(Entry.Value.SlotId);
	}
	return true;
}

EWProgressionResult FWRuneCraftingRules::Craft(FWProgressionState& Candidate, FName RecipeId) const
{
	const auto* Recipe = Recipes.Find(RecipeId);
	if (!Recipe)
		return EWProgressionResult::InvalidDefinition;
	if (Candidate.RuneMaterials.FindRef(Recipe->MaterialId) < Recipe->MaterialCount)
		return EWProgressionResult::InsufficientMaterials;
	TArray<FName> Ids;
	Slots.GetKeys(Ids);
	Ids.Sort(FNameLexicalLess());
	for (FName Slot : Ids)
	{
		if (!Slots[Slot].bStorage || !CanOccupy(Recipe->ResultRuneId, Slot))
			continue;
		bool bOccupied = false;
		for (const auto& Entry : Candidate.PermanentRunes)
			bOccupied |= Entry.Value.SlotId == Slot;
		if (bOccupied)
			continue;
		// 보관칸 확보 후 사본에서 차감/지급을 함께 준비한다. 저장 전 실제 보유 상태는 불변이다.
		Candidate.RuneMaterials[Recipe->MaterialId] -= Recipe->MaterialCount;
		if (Candidate.RuneMaterials[Recipe->MaterialId] == 0)
			Candidate.RuneMaterials.Remove(Recipe->MaterialId);
		FWPermanentRune Rune;
		Rune.DefinitionId = Recipe->ResultRuneId;
		Rune.SlotId = Slot;
		Candidate.PermanentRunes.Add(FGuid::NewGuid(), Rune);
		return EWProgressionResult::Accepted;
	}
	return EWProgressionResult::InventoryFull;
}

EWProgressionResult FWRuneCraftingRules::Move(FWProgressionState& Candidate, FGuid ItemId, FName Source, FName Target) const
{
	auto* Rune = Candidate.PermanentRunes.Find(ItemId);
	if (!Rune || Rune->SlotId != Source)
		return EWProgressionResult::StaleRequest;
	if (Source == Target || !CanOccupy(Rune->DefinitionId, Target))
		return EWProgressionResult::WrongSlot;
	for (const auto& Entry : Candidate.PermanentRunes)
		if (Entry.Value.SlotId == Target)
			return EWProgressionResult::InventoryFull;
	Rune->SlotId = Target;
	return EWProgressionResult::Accepted;
}

FText WRuneCraftingText(const FString& Key)
{
	const auto* Table = GetDefault<UWRuneCraftingSettings>()->TextTable.LoadSynchronous();
	return Table ? FText::FromStringTable(Table->GetStringTableId(), Key) : FText::GetEmpty();
}
