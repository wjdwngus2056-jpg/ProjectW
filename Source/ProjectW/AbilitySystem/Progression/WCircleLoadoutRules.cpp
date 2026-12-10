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

TArray<FName> FWCircleLoadoutRules::OrderedBasics() const { return Ordered(Basics); }

bool FWCircleLoadoutRules::InitializeBasics(const UDataTable* CircleTable, const UDataTable* HotbarTable,
	const UDataTable* BasicTable, FString& Error)
{
	Circles.Empty();
	Hotbar.Empty();
	Basics.Empty();
	if (!CircleTable || CircleTable->GetRowStruct() != FWCircleDefinition::StaticStruct() ||
		!HotbarTable || HotbarTable->GetRowStruct() != FWHotbarDefinition::StaticStruct() ||
		!BasicTable || BasicTable->GetRowStruct() != FWBasicSkillDefinition::StaticStruct())
	{
		Error = TEXT("Basic/circle/hotbar definitions missing or incompatible");
		return false;
	}
	TSet<FName> SlotIds;
	for (FName Id : CircleTable->GetRowNames())
	{
		const auto Row = *CircleTable->FindRow<FWCircleDefinition>(Id, TEXT("BasicLoadout"));
		if (Id.IsNone() || Row.SkillSlotId.IsNone() || SlotIds.Contains(Row.SkillSlotId))
			return false;
		Circles.Add(Id, Row);
		SlotIds.Add(Row.SkillSlotId);
	}
	TSet<FKey> Keys;
	for (FName Id : HotbarTable->GetRowNames())
	{
		const auto Row = *HotbarTable->FindRow<FWHotbarDefinition>(Id, TEXT("BasicLoadout"));
		if (SlotIds.Contains(Id) || !Row.DefaultKey.IsValid() || Keys.Contains(Row.DefaultKey))
			return false;
		Hotbar.Add(Id, Row);
		Keys.Add(Row.DefaultKey);
	}
	TSet<FName> AbilityIds;
	TSet<FName> InitialRoles;
	for (FName Id : BasicTable->GetRowNames())
	{
		auto Row = *BasicTable->FindRow<FWBasicSkillDefinition>(Id, TEXT("BasicLoadout"));
		UClass* Class = Row.AbilityClass.LoadSynchronous();
		const auto* Ability = Class ? Class->GetDefaultObject<UWAbility>() : nullptr;
		if (!Ability || Class->HasAnyClassFlags(CLASS_Abstract) || !Ability->IsDefinitionValid() ||
			AbilityIds.Contains(Ability->GetAbilityId()) || !Hotbar.Contains(Row.HotbarSlotId) || Row.DisplayName.IsEmpty() ||
			(!Row.InitialCircleId.IsNone() && (!Row.bUsesCircle || !Circles.Contains(Row.InitialCircleId))) ||
			(Row.bInitiallySelected && InitialRoles.Contains(Row.HotbarSlotId)))
		{
			Error = TEXT("Invalid basic definition: ") + Id.ToString();
			return false;
		}
		if (Row.bInitiallySelected)
			InitialRoles.Add(Row.HotbarSlotId);
		AbilityIds.Add(Ability->GetAbilityId());
		Basics.Add(Id, Row);
	}
	return !Basics.IsEmpty() && Circles.Num() >= 4;
}

bool FWCircleLoadoutRules::ValidateBasics(const FWProgressionState& State, FString& Error) const
{
	if (State.LoadoutVersion != 2 || !State.EquippedNodes.IsEmpty())
	{
		Error = TEXT("Unsupported basic loadout version");
		return false;
	}
	TSet<FName> Roles;
	for (const auto& Entry : State.CircleNodes)
	{
		const auto* Circle = Circles.Find(Entry.Key);
		const auto* Basic = Basics.Find(Entry.Value);
		if (!Circle || !Circle->bInitiallyUnlocked || !Basic || !Basic->bUsesCircle ||
			Roles.Contains(Basic->HotbarSlotId) || State.HotbarNodes.FindRef(Basic->HotbarSlotId) != Entry.Value)
		{
			Error = TEXT("Invalid basic circle placement: ") + Entry.Value.ToString();
			return false;
		}
		Roles.Add(Basic->HotbarSlotId);
	}
	for (const auto& Entry : State.HotbarNodes)
	{
		const auto* Basic = Basics.Find(Entry.Value);
		if (!Basic || Basic->HotbarSlotId != Entry.Key ||
			(Basic->bUsesCircle && !State.CircleNodes.FindKey(Entry.Value)) ||
			(!Basic->bUsesCircle && State.CircleNodes.FindKey(Entry.Value)))
		{
			Error = TEXT("Invalid basic input role: ") + Entry.Value.ToString();
			return false;
		}
	}
	return true;
}

bool FWCircleLoadoutRules::MigrateBasics(FWProgressionState& State) const
{
	if (State.LoadoutVersion == 2)
		return false;
	// 옛 액티브 트리의 유효한 기본형 위치만 보존한다. 진압포와 역할 중복은 새 장착에 넘기지 않는다.
	TMap<FName, FName> Preserved;
	TSet<FName> Roles;
	for (FName CircleId : OrderedCircles())
	{
		const FName Id = State.CircleNodes.FindRef(CircleId);
		const auto* Basic = Basics.Find(Id);
		if (Basic && Basic->bUsesCircle && !Roles.Contains(Basic->HotbarSlotId))
		{
			Preserved.Add(CircleId, Id);
			Roles.Add(Basic->HotbarSlotId);
		}
	}
	State.CircleNodes = MoveTemp(Preserved);
	State.HotbarNodes.Empty();
	State.EquippedNodes.Empty();
	for (const auto& Entry : State.CircleNodes)
		State.HotbarNodes.Add(Basics[Entry.Value].HotbarSlotId, Entry.Value);
	for (FName Id : OrderedBasics())
	{
		const auto& Basic = Basics[Id];
		if (!Basic.bInitiallySelected || State.HotbarNodes.Contains(Basic.HotbarSlotId))
			continue;
		if (!Basic.bUsesCircle)
			State.HotbarNodes.Add(Basic.HotbarSlotId, Id);
		else
		{
			FName Circle = Basic.InitialCircleId;
			if (Circle.IsNone() || State.CircleNodes.Contains(Circle) || !Circles[Circle].bInitiallyUnlocked)
			{
				Circle = NAME_None;
				for (FName Candidate : OrderedCircles())
					if (Circles[Candidate].bInitiallyUnlocked && !State.CircleNodes.Contains(Candidate))
					{
						Circle = Candidate;
						break;
					}
			}
			if (!Circle.IsNone())
			{
				State.CircleNodes.Add(Circle, Id);
				State.HotbarNodes.Add(Basic.HotbarSlotId, Id);
			}
		}
	}
	State.LoadoutVersion = 2;
	return true;
}

EWProgressionResult FWCircleLoadoutRules::PlaceBasic(FWProgressionState& Candidate, FName BasicId, FName Target) const
{
	const auto* Basic = Basics.Find(BasicId);
	if (!Basic || !Basic->AllowedCharacterTypes.IsEmpty())
		return EWProgressionResult::Unavailable;
	FName CircleId;
	for (const auto& Entry : Circles)
		if (Entry.Value.SkillSlotId == Target && Entry.Value.bInitiallyUnlocked)
			CircleId = Entry.Key;
	if ((Basic->bUsesCircle && CircleId.IsNone()) || (!Basic->bUsesCircle && Target != Basic->HotbarSlotId))
		return EWProgressionResult::WrongSlot;
	auto Copy = Candidate;
	const FName PreviousRoleSkill = Copy.HotbarNodes.FindRef(Basic->HotbarSlotId);
	FName Source;
	if (const FName* Found = Copy.CircleNodes.FindKey(PreviousRoleSkill))
		Source = *Found;
	if (Basic->bUsesCircle)
	{
		const FName Displaced = Copy.CircleNodes.FindRef(CircleId);
		if (!Source.IsNone())
			Copy.CircleNodes.Remove(Source);
		Copy.CircleNodes.Remove(CircleId);
		// 이동할 원래 자리가 있으면 맞바꾼다. 새 역할로 덮어쓰면 밀린 입력도 함께 해제한다.
		if (!Displaced.IsNone() && Displaced != PreviousRoleSkill)
		{
			if (!Source.IsNone())
				Copy.CircleNodes.Add(Source, Displaced);
			else
				Copy.HotbarNodes.Remove(Basics[Displaced].HotbarSlotId);
		}
		Copy.CircleNodes.Add(CircleId, BasicId);
	}
	Copy.HotbarNodes.Add(Basic->HotbarSlotId, BasicId);
	FString Error;
	if (!ValidateBasics(Copy, Error))
		return EWProgressionResult::InvalidState;
	Candidate = MoveTemp(Copy);
	return EWProgressionResult::Accepted;
}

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
