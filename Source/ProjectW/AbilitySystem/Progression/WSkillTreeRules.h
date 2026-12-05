// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WSkillTreeDefinition.h"
#include "WSkillTreeEffect.h"
#include "WSkillEquipRequest.h"
#include "ProjectW/Systems/Progression/WProgressionState.h"

class UDataTable;

/** UI·월드·저장에 의존하지 않고 후보 상태만 검증하는 규칙이다. */
class PROJECTW_API FWSkillTreeRules
{
public:
	/** 누락 참조와 순환 경로를 노드 ID가 포함된 진단으로 반환한다. 일부 트리도 구매하지 않는다. */
	bool Initialize(const UDataTable* Table, TArray<FString>& Errors);
	bool ValidateState(const FWProgressionState& State, FString& Error) const;
	EWProgressionResult CanPurchase(const FWProgressionState& State, FName NodeId) const;
	EWProgressionResult Purchase(FWProgressionState& Candidate, FName NodeId) const;
	/** 취소·호환되지 않는 슬롯·오래된 드래그에는 후보 상태도 바꾸지 않는다. */
	EWProgressionResult Equip(FWProgressionState& Candidate, const FWLearnedSkillDrag& Request,
		const FGuid& OwnerId, int64 Revision, EWAbilitySlot TargetSlot) const;
	bool AddInitialNodes(FWProgressionState& Candidate) const;
	EWProgressionResult Reward(FWProgressionState& Candidate, const FGuid& AttemptId, FName MissionId,
		int64 BaseAmount, int64& GrantedAmount) const;
	FWSkillTreeBenefits GetBenefits(const FWProgressionState& State) const;
	const TMap<FName, FWSkillTreeNode>& GetNodes() const { return Nodes; }
	bool IsValid() const { return bValid; }

private:
	TMap<FName, FWSkillTreeNode> Nodes;
	// 에셋 수명은 소유 Subsystem의 UPROPERTY 배열이 유지한다.
	TMap<FName, UWSkillTreeEffect*> Effects;
	bool bValid = false;
};
