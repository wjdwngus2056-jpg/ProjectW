// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCircleLoadoutRules.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"

namespace
{
	template<typename T> TArray<FName> Ordered(const TMap<FName, T>& Values)
	{
		TArray<FName> Ids;
		Values.GetKeys(Ids);
		Ids.Sort([&Values](FName A, FName B)
		{
			return Values[A].DisplayOrder == Values[B].DisplayOrder ? A.LexicalLess(B) : Values[A].DisplayOrder < Values[B].DisplayOrder;
		});
		return Ids;
	}
}

TArray<FName> FWCircleLoadoutRules::OrderedCircles() const { return Ordered(Circles); }
TArray<FName> FWCircleLoadoutRules::OrderedHotbar() const { return Ordered(Hotbar); }

bool FWCircleLoadoutRules::Initialize(const UDataTable* CircleTable, const UDataTable* HotbarTable,
	const FWSkillTreeRules& Tree, FString& Error)
{
	Circles.Empty();
	Hotbar.Empty();
	Error.Empty();
	if (!CircleTable || CircleTable->GetRowStruct() != FWCircleDefinition::StaticStruct() ||
		!HotbarTable || HotbarTable->GetRowStruct() != FWHotbarDefinition::StaticStruct())
	{
		Error = TEXT("Circle/Hotbar DataTable row type missing or incompatible");
		return false;
	}
	TSet<FName> Slots;
	for (FName Id : CircleTable->GetRowNames())
	{
		const auto& Row = *CircleTable->FindRow<FWCircleDefinition>(Id, TEXT("CircleLoadout"));
		const auto* Node = Tree.GetNodes().Find(Row.InitialNodeId);
		const auto* Effect = Node ? Cast<UWLearnAbilityEffect>(Node->Effect.Get()) : nullptr;
		const auto* LegacyNode = Tree.GetNodes().Find(Row.LegacyInitialNodeId);
		const auto* LegacyEffect = LegacyNode ? Cast<UWLearnAbilityEffect>(LegacyNode->Effect.Get()) : nullptr;
		if (Id.IsNone() || Row.SkillSlotId.IsNone() || Slots.Contains(Row.SkillSlotId) ||
			(!Row.InitialNodeId.IsNone() && (!Effect || !Effect->AbilityClass || !Node->Prerequisites.IsEmpty())) ||
			(!Row.LegacyInitialNodeId.IsNone() && (!LegacyEffect || !LegacyEffect->AbilityClass || !LegacyNode->bImplemented)))
		{
			Error = FString::Printf(TEXT("Invalid circle skill slot or initial node: %s"), *Id.ToString());
			return false;
		}
		Slots.Add(Row.SkillSlotId);
		Circles.Add(Id, Row);
	}
	TSet<FKey> DefaultKeys;
	for (FName Id : HotbarTable->GetRowNames())
	{
		const auto& Row = *HotbarTable->FindRow<FWHotbarDefinition>(Id, TEXT("CircleLoadout"));
		if (Id.IsNone() || Slots.Contains(Id) || !Row.DefaultKey.IsValid() || Row.DefaultKey.IsGamepadKey() ||
			Row.DefaultKey.IsModifierKey() || Row.DefaultKey.IsAxis1D() || Row.DefaultKey.IsAxis2D() ||
			Row.DefaultKey.IsAxis3D() || DefaultKeys.Contains(Row.DefaultKey))
		{
			Error = FString::Printf(TEXT("Invalid hotbar input: %s"), *Id.ToString());
			return false;
		}
		Slots.Add(Id);
		DefaultKeys.Add(Row.DefaultKey);
		Hotbar.Add(Id, Row);
	}
	if (Circles.IsEmpty() || Hotbar.IsEmpty())
	{
		Error = TEXT("Circle/Hotbar definitions must contain at least one row");
		return false;
	}
	return true;
}

bool FWCircleLoadoutRules::Validate(const FWProgressionState& State, const FWSkillTreeRules& Tree, FString& Error) const
{
	if (State.LoadoutVersion == 0)
	{
		if (!State.CircleNodes.IsEmpty() || !State.HotbarNodes.IsEmpty())
		{
			Error = TEXT("Mixed legacy/circle loadout version");
			return false;
		}
		return true;
	}
	if (State.LoadoutVersion != 1 || !State.EquippedNodes.IsEmpty())
	{
		Error = TEXT("Unsupported or mixed circle loadout version");
		return false;
	}
	const auto Benefits = Tree.GetBenefits(State);
	TSet<FName> AbilityIds;
	for (const auto& Entry : State.CircleNodes)
	{
		const auto* Circle = Circles.Find(Entry.Key);
		const auto* Class = Benefits.AbilitiesByNode.Find(Entry.Value);
		const UWAbility* Ability = Class ? Class->GetDefaultObject() : nullptr;
		if (!Circle || !Circle->bInitiallyUnlocked || !Ability || AbilityIds.Contains(Ability->GetAbilityId()))
		{
			Error = FString::Printf(TEXT("Invalid/duplicate equipped circle skill: %s -> %s"), *Entry.Key.ToString(), *Entry.Value.ToString());
			return false;
		}
		AbilityIds.Add(Ability->GetAbilityId());
	}
	TSet<FName> BoundNodes;
	for (const auto& Entry : State.HotbarNodes)
	{
		// 해제한 스킬의 단축바 참조는 유효하지만 실행은 실제 서클 장착 여부로 다시 검사한다.
		if (!Hotbar.Contains(Entry.Key) || !Benefits.AbilitiesByNode.Contains(Entry.Value) || BoundNodes.Contains(Entry.Value))
		{
			Error = FString::Printf(TEXT("Invalid/duplicate hotbar reference: %s -> %s"), *Entry.Key.ToString(), *Entry.Value.ToString());
			return false;
		}
		BoundNodes.Add(Entry.Value);
	}
	return true;
}

bool FWCircleLoadoutRules::Migrate(FWProgressionState& State, const FWSkillTreeRules& Tree, bool bExistingSave) const
{
	if (State.LoadoutVersion != 0)
		return false;
	const auto CircleIds = OrderedCircles();
	const auto BarIds = OrderedHotbar();
	for (int32 Index = 0; Index < CircleIds.Num(); ++Index)
	{
		const auto& Circle = Circles[CircleIds[Index]];
		if (!Circle.bInitiallyUnlocked)
			continue;
		const EWAbilitySlot LegacySlot = Index == 0 ? EWAbilitySlot::BasicAttack : EWAbilitySlot::SpecialAttack;
		FName Node = Index < 2 ? State.EquippedNodes.FindRef(LegacySlot) : NAME_None;
		// 기존 디스크 기록의 암묵적 특수 슬롯은 데이터로 명시해 보존한다. 새 진행과 구분한다.
		if (Node.IsNone() && bExistingSave)
			Node = Circle.LegacyInitialNodeId;
		if (Node.IsNone())
			Node = Circle.InitialNodeId;
		if (Node.IsNone())
			continue;
		// 기존 캐릭터가 기본 제공하던 술법만 이행한다. 재화·구매 이력·보상 영수증은 건드리지 않는다.
		State.LearnedNodes.Add(Node);
		if (State.CircleNodes.FindKey(Node))
			continue;
		State.CircleNodes.Add(CircleIds[Index], Node);
		if (BarIds.IsValidIndex(Index))
			State.HotbarNodes.Add(BarIds[Index], Node);
	}
	State.EquippedNodes.Empty();
	State.LoadoutVersion = 1;
	return true;
}

EWProgressionResult FWCircleLoadoutRules::Place(FWProgressionState& Candidate, const FWSkillTreeRules& Tree,
	const FWLearnedSkillDrag& Request, const FGuid& Owner, int64 Revision, FName Target, bool bHotbar) const
{
	if (Request.OwnerId != Owner || Request.Revision != Revision)
		return EWProgressionResult::StaleRequest;
	if (!Tree.GetBenefits(Candidate).AbilitiesByNode.Contains(Request.NodeId))
		return EWProgressionResult::NotLearned;
	FName CircleId;
	for (const auto& Entry : Circles)
		if (Entry.Value.SkillSlotId == Target && Entry.Value.bInitiallyUnlocked)
			CircleId = Entry.Key;
	if ((bHotbar && (!Hotbar.Contains(Target) || !Candidate.CircleNodes.FindKey(Request.NodeId))) ||
		(!bHotbar && CircleId.IsNone()))
		return EWProgressionResult::WrongSlot;

	auto Copy = Candidate;
	auto& Slots = bHotbar ? Copy.HotbarNodes : Copy.CircleNodes;
	const FName TargetId = bHotbar ? Target : CircleId;
	const FName Previous = Slots.FindRef(TargetId);
	if (const FName* SourcePtr = Slots.FindKey(Request.NodeId))
	{
		const FName Source = *SourcePtr;
		Slots.Remove(Source);
		if (!Previous.IsNone() && Previous != Request.NodeId)
			Slots.Add(Source, Previous);
	}
	Slots.Add(TargetId, Request.NodeId);
	if (!bHotbar && !Copy.HotbarNodes.FindKey(Request.NodeId))
	{
		for (FName Slot : OrderedHotbar())
			if (!Copy.HotbarNodes.Contains(Slot))
			{
				Copy.HotbarNodes.Add(Slot, Request.NodeId);
				break;
			}
	}
	FString Error;
	if (!Validate(Copy, Tree, Error))
		return EWProgressionResult::InvalidState;
	Candidate = MoveTemp(Copy);
	return EWProgressionResult::Accepted;
}
