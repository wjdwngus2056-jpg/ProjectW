// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeDefinition.h"
#include "WSkillTreeEffect.h"
#include "Misc/DataValidation.h"

bool FWSkillTreeNode::ValidateDefinition(FString& Error) const
{
	if (NodeId.IsNone() || Cost < 0 || static_cast<uint8>(Branch) > static_cast<uint8>(EWSkillTreeBranch::Strategy) ||
		!FMath::IsFinite(Position.X) || !FMath::IsFinite(Position.Y))
	{
		Error = TEXT("노드 ID·계열·비용·위치가 올바르지 않습니다.");
		return false;
	}
	TSet<FName> Unique;
	if (bInitiallyLearned && (Cost != 0 || !Prerequisites.IsEmpty()))
	{
		Error = TEXT("기본 제공 노드는 비용 0이고 선행 조건이 없어야 합니다.");
		return false;
	}
	for (FName Id : Prerequisites)
	{
		if (Id.IsNone() || Id == NodeId || Unique.Contains(Id))
		{
			Error = TEXT("비어 있거나 자기 자신·중복인 선행 참조입니다: ") + Id.ToString();
			return false;
		}
		Unique.Add(Id);
	}
	const auto* Definition = Effect.LoadSynchronous();
	if (!Definition)
	{
		Error = TEXT("효과 참조를 불러올 수 없습니다: ") + Effect.ToString();
		return false;
	}
	return Definition->Validate(Error);
}

#if WITH_EDITOR
EDataValidationResult FWSkillTreeNode::IsDataValid(FDataValidationContext& Context) const
{
	FString Error;
	if (!ValidateDefinition(Error))
	{
		Context.AddError(FText::FromString(NodeId.ToString() + TEXT(": ") + Error));
		return EDataValidationResult::Invalid;
	}
	return EDataValidationResult::Valid;
}
#endif
