// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeRules.h"
#include "Engine/DataTable.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"

bool FWSkillTreeRules::Initialize(const UDataTable* Table, TArray<FString>& Errors)
{
	Nodes.Empty();
	Effects.Empty();
	bValid = false;
	Errors.Empty();
	if (!Table || Table->GetRowStruct() != FWSkillTreeNode::StaticStruct() ||
		Table->GetRowMap().IsEmpty() || Table->GetRowMap().Num() > 1024)
	{
		Errors.Add(TEXT("스킬트리 테이블에는 올바른 행 타입과 1~1024개 노드가 필요합니다."));
		return false;
	}

	for (const auto& Entry : Table->GetRowMap())
	{
		const FWSkillTreeNode& Node = *reinterpret_cast<const FWSkillTreeNode*>(Entry.Value);
		Nodes.Add(Entry.Key, Node);
		FString Error;
		UWSkillTreeEffect* Effect = Node.Effect.LoadSynchronous();
		if (Node.NodeId != Entry.Key)
		{
			Errors.Add(FString::Printf(TEXT("노드 %s: 행 ID·계열·비용·위치가 올바르지 않습니다."), *Entry.Key.ToString()));
		}
		if (!Node.ValidateDefinition(Error))
		{
			Errors.Add(FString::Printf(TEXT("노드 %s 효과 %s: %s"), *Entry.Key.ToString(),
				*Node.Effect.ToString(), Effect ? *Error : TEXT("효과 참조를 불러올 수 없습니다.")));
		}
		Effects.Add(Entry.Key, Effect);
	}

	// 모든 참조를 먼저 검사하여 누락 노드를 DFS에서 역참조하지 않는다.
	for (const auto& Entry : Nodes)
	{
		TSet<FName> Unique;
		for (FName Required : Entry.Value.Prerequisites)
		{
			if (!Nodes.Contains(Required) || Unique.Contains(Required))
				Errors.Add(FString::Printf(TEXT("노드 %s -> %s: 선행 참조 누락 또는 중복입니다."),
					*Entry.Key.ToString(), *Required.ToString()));
			Unique.Add(Required);
		}
	}
	if (!Errors.IsEmpty())
		return false;

	TMap<FName, uint8> Marks;
	TArray<FName> Path;
	TFunction<void(FName)> Visit = [&](FName Id)
	{
		const uint8 Mark = Marks.FindRef(Id);
		if (Mark == 2)
			return;
		if (Mark == 1)
		{
			FString Cycle;
			for (int32 Index = Path.Find(Id); Index < Path.Num(); ++Index)
				Cycle += Path[Index].ToString() + TEXT(" -> ");
			Errors.Add(TEXT("스킬트리 순환: ") + Cycle + Id.ToString());
			return;
		}
		Marks.Add(Id, 1);
		Path.Add(Id);
		for (FName Required : Nodes[Id].Prerequisites)
			Visit(Required);
		Path.Pop();
		Marks.Add(Id, 2);
	};
	for (const auto& Entry : Nodes)
		Visit(Entry.Key);
	bValid = Errors.IsEmpty();
	return bValid;
}

bool FWSkillTreeRules::ValidateState(const FWProgressionState& State, FString& Error) const
{
	if (!bValid || State.Currency < 0)
	{
		Error = TEXT("정의가 유효하지 않거나 잔액이 음수입니다.");
		return false;
	}
	for (FName Id : State.LearnedNodes)
	{
		const auto* Node = Nodes.Find(Id);
		if (!Node || !Node->bImplemented)
		{
			Error = TEXT("저장된 습득 노드가 정의에 없습니다: ") + Id.ToString();
			return false;
		}
		for (FName Required : Node->Prerequisites)
		{
			if (!State.LearnedNodes.Contains(Required))
			{
				Error = FString::Printf(TEXT("저장 노드 %s의 선행 %s가 없습니다."), *Id.ToString(), *Required.ToString());
				return false;
			}
		}
	}
	const FWSkillTreeBenefits Benefits = GetBenefits(State);
	TSet<FName> AbilityIds;
	for (const auto& Entry : State.EquippedNodes)
	{
		const auto* AbilityClass = Benefits.AbilitiesByNode.Find(Entry.Value);
		const UWAbility* Ability = AbilityClass ? AbilityClass->GetDefaultObject() : nullptr;
		if (!Ability || Ability->GetAllowedSlot() != Entry.Key || AbilityIds.Contains(Ability->GetAbilityId()))
		{
			Error = TEXT("저장된 장착 노드·슬롯이 유효하지 않습니다: ") + Entry.Value.ToString();
			return false;
		}
		AbilityIds.Add(Ability->GetAbilityId());
	}
	for (const auto& Entry : State.RewardReceipts)
	{
		if (!Entry.Key.IsValid() || Entry.Value.MissionId.IsNone() || Entry.Value.BaseAmount < 0 ||
			Entry.Value.GrantedAmount < Entry.Value.BaseAmount)
		{
			Error = TEXT("성공 시도 보상 영수증이 유효하지 않습니다.");
			return false;
		}
	}
	return true;
}

EWProgressionResult FWSkillTreeRules::CanPurchase(const FWProgressionState& State, FName NodeId) const
{
	if (!bValid)
		return EWProgressionResult::InvalidDefinition;
	const auto* Node = Nodes.Find(NodeId);
	if (!Node)
		return EWProgressionResult::UnknownNode;
	if (State.LearnedNodes.Contains(NodeId))
		return EWProgressionResult::AlreadyLearned;
	// UI의 버튼 상태와 별개로 직접 구매 요청도 재화를 소비하기 전에 차단한다.
	if (!Node->bImplemented)
		return EWProgressionResult::Unavailable;
	for (FName Required : Node->Prerequisites)
	{
		if (!State.LearnedNodes.Contains(Required))
			return EWProgressionResult::MissingPrerequisite;
	}
	return State.Currency < Node->Cost ? EWProgressionResult::InsufficientCurrency : EWProgressionResult::Accepted;
}

EWProgressionResult FWSkillTreeRules::Purchase(FWProgressionState& Candidate, FName NodeId) const
{
	const auto Result = CanPurchase(Candidate, NodeId);
	if (Result == EWProgressionResult::Accepted)
	{
		// 후보 사본만 수정한다. 저장 성공 전까지 현재 상태는 바뀌지 않는다.
		Candidate.Currency -= Nodes[NodeId].Cost;
		Candidate.LearnedNodes.Add(NodeId);
	}
	return Result;
}

bool FWSkillTreeRules::AddInitialNodes(FWProgressionState& Candidate) const
{
	bool bChanged = false;
	if (bValid)
	{
		for (const auto& Entry : Nodes)
		{
			if (Entry.Value.bInitiallyLearned && !Candidate.LearnedNodes.Contains(Entry.Key))
			{
				Candidate.LearnedNodes.Add(Entry.Key);
				bChanged = true;
			}
		}
	}
	return bChanged;
}

EWProgressionResult FWSkillTreeRules::Equip(FWProgressionState& Candidate, const FWLearnedSkillDrag& Request,
	const FGuid& OwnerId, int64 Revision, EWAbilitySlot TargetSlot) const
{
	if (!bValid)
		return EWProgressionResult::InvalidDefinition;
	if (!OwnerId.IsValid() || Request.OwnerId != OwnerId || Request.Revision != Revision)
		return EWProgressionResult::StaleRequest;
	if (!Candidate.LearnedNodes.Contains(Request.NodeId))
		return EWProgressionResult::NotLearned;
	const auto Benefits = GetBenefits(Candidate);
	const auto* Class = Benefits.AbilitiesByNode.Find(Request.NodeId);
	if (!Class)
		return EWProgressionResult::UnknownNode;
	const UWAbility* Definition = Class->GetDefaultObject();
	if (Definition->GetAllowedSlot() != TargetSlot)
		return EWProgressionResult::WrongSlot;
	auto Prepared = Candidate;
	Prepared.EquippedNodes.Add(TargetSlot, Request.NodeId);
	FString Error;
	if (!ValidateState(Prepared, Error))
		return EWProgressionResult::InvalidState;
	Candidate = MoveTemp(Prepared);
	return EWProgressionResult::Accepted;
}

FWSkillTreeBenefits FWSkillTreeRules::GetBenefits(const FWProgressionState& State) const
{
	FWSkillTreeBenefits Benefits;
	if (!bValid)
		return Benefits;
	// 부동소수 합산 순서도 재시작 전후에 같도록 안정 ID 순서로 계산한다.
	TArray<FName> Learned = State.LearnedNodes.Array();
	Learned.Sort(FNameLexicalLess());
	for (FName Id : Learned)
	{
		if (UWSkillTreeEffect* const* Effect = Effects.Find(Id); Effect && *Effect)
			(*Effect)->Accumulate(Id, Benefits);
	}
	return Benefits;
}

EWProgressionResult FWSkillTreeRules::Reward(FWProgressionState& Candidate, const FGuid& AttemptId,
	FName MissionId, int64 BaseAmount, int64& GrantedAmount) const
{
	GrantedAmount = 0;
	if (!bValid)
		return EWProgressionResult::InvalidDefinition;
	if (!AttemptId.IsValid() || MissionId.IsNone() || BaseAmount < 0)
		return EWProgressionResult::InvalidReward;
	if (const auto* Receipt = Candidate.RewardReceipts.Find(AttemptId))
	{
		if (Receipt->MissionId != MissionId || Receipt->BaseAmount != BaseAmount)
			return EWProgressionResult::InvalidReward;
		GrantedAmount = Receipt->GrantedAmount;
		return EWProgressionResult::AlreadyRewarded;
	}

	// 정수 bp 합산 후 소수 재화를 버린다. 큰 기본 보상에서도 중간 곱셈이 넘치지 않게 분해한다.
	const int64 BonusBP = GetBenefits(Candidate).CurrencyBonusBasisPoints;
	const int64 Whole = BaseAmount / 10000;
	const int64 RemainderBonus = (BaseAmount % 10000) * BonusBP / 10000;
	const int64 Limit = MAX_int64;
	if (BonusBP > 0 && Whole > (Limit - RemainderBonus) / BonusBP)
		return EWProgressionResult::Overflow;
	const int64 Bonus = Whole * BonusBP + RemainderBonus;
	if (BaseAmount > Limit - Bonus || Candidate.Currency > Limit - BaseAmount - Bonus)
		return EWProgressionResult::Overflow;
	GrantedAmount = BaseAmount + Bonus;
	Candidate.Currency += GrantedAmount;
	FWProgressionRewardReceipt Receipt;
	Receipt.MissionId = MissionId;
	Receipt.BaseAmount = BaseAmount;
	Receipt.GrantedAmount = GrantedAmount;
	Candidate.RewardReceipts.Add(AttemptId, Receipt);
	return EWProgressionResult::Accepted;
}
