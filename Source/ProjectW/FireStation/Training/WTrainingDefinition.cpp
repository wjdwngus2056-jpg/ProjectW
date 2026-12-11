// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTrainingDefinition.h"
#include "Internationalization/StringTable.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeRules.h"

FText WTrainingText(const FString& Key)
{
	const auto* Table = GetDefault<UWTrainingSettings>()->TextTable.LoadSynchronous();
	return Table ? FText::FromStringTable(Table->GetStringTableId(), Key) : FText::GetEmpty();
}

bool FWTrainingRules::Initialize(const UDataTable* Table, const FWSkillTreeRules& Skills, FString& Error)
{
	Npcs.Empty();
	if (!Skills.IsValid() || !Table || Table->GetRowStruct() != FWTrainingNpcDefinition::StaticStruct())
	{
		Error = TEXT("NPC 훈련 정의 테이블이 올바르지 않습니다.");
		return false;
	}
	// 액티브·무료 자동 지급·미구현 효과가 새 패시브 경로로 들어오지 않게 전체 정의를 확인한다.
	for (const auto& Entry : Skills.GetNodes())
	{
		const auto& Node = Entry.Value;
		const auto* Effect = Node.Effect.LoadSynchronous();
		if (Node.bInitiallyLearned || !Node.bImplemented || !Effect || !Effect->IsPassive())
		{
			Error = TEXT("훈련에는 구현된 수동 습득 패시브만 허용합니다: ") + Entry.Key.ToString();
			return false;
		}
	}
	TSet<FName> AllOffered;
	for (const auto& Entry : Table->GetRowMap())
	{
		const auto& Npc = *reinterpret_cast<const FWTrainingNpcDefinition*>(Entry.Value);
		if (Npc.NpcId.IsNone() || Npc.NpcId != Entry.Key || Npc.DisplayName.IsEmpty() || Npc.OfferedNodes.IsEmpty())
		{
			Error = TEXT("NPC ID·표시 이름·제공 목록을 확인하세요: ") + Entry.Key.ToString();
			return false;
		}
		TSet<FName> Unique;
		for (FName Id : Npc.OfferedNodes)
		{
			const auto* Node = Skills.GetNodes().Find(Id);
			if (!Node || Unique.Contains(Id))
			{
				Error = TEXT("NPC 제공 노드 누락·중복: ") + Id.ToString();
				return false;
			}
			for (FName Required : Node->Prerequisites)
				if (!Npc.OfferedNodes.Contains(Required))
				{
					Error = TEXT("NPC 제공 목록에서 선행 노드를 찾을 수 없습니다: ") + Required.ToString();
					return false;
				}
			Unique.Add(Id);
			AllOffered.Add(Id);
		}
		Npcs.Add(Entry.Key, Npc);
	}
	if (AllOffered.Num() != Skills.GetNodes().Num())
	{
		Error = TEXT("제공 NPC가 없는 패시브가 있습니다.");
		return false;
	}
	return true;
}

bool FWTrainingRules::ValidateNpcIds(const TSet<FName>& Ids) const
{
	for (FName Id : Ids)
		if (!Npcs.Contains(Id))
			return false;
	return true;
}

bool FWTrainingRules::ValidateState(const FWProgressionState& State, FString& Error) const
{
	if (State.NpcProgressionVersion != 1 || !ValidateNpcIds(State.RecruitedNpcIds))
	{
		Error = TEXT("영구 NPC 합류 상태를 확인할 수 없습니다.");
		return false;
	}
	for (const auto& Entry : State.RewardReceipts)
	{
		const auto& Receipt = Entry.Value;
		if (!ValidateNpcIds(Receipt.RescuedNpcIds))
		{
			Error = TEXT("NPC 구출 영수증이 올바르지 않습니다.");
			return false;
		}
		for (FName Id : Receipt.RescuedNpcIds)
			if (Receipt.bNpcsSettled && !State.RecruitedNpcIds.Contains(Id))
			{
				Error = TEXT("정산한 NPC가 합류 목록에 없습니다: ") + Id.ToString();
				return false;
			}
	}
	return true;
}
