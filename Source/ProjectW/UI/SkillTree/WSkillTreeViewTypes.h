// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeDefinition.h"
#include "WSkillTreeViewTypes.generated.h"

UENUM(BlueprintType)
enum class EWSkillNodeDisplayState : uint8
{
	Locked,
	Affordable,
	InsufficientCurrency,
	Learned
};

/** 도메인·월드 참조 없는 노드 표시 계약이다. 화면 위치는 구매 조건에 영향을 주지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSkillTreeNodeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName NodeId;

	UPROPERTY(BlueprintReadOnly)
	EWSkillTreeBranch Branch = EWSkillTreeBranch::Firefighting;

	UPROPERTY(BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly)
	FText Description;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> Prerequisites;

	UPROPERTY(BlueprintReadOnly)
	int64 Cost = 0;

	UPROPERTY(BlueprintReadOnly)
	FVector2D Position = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly)
	EWSkillNodeDisplayState State = EWSkillNodeDisplayState::Locked;

	UPROPERTY(BlueprintReadOnly)
	bool bActive = false;

	UPROPERTY(BlueprintReadOnly)
	bool bEquipped = false;

	UPROPERTY(BlueprintReadOnly)
	bool bDevelopmentSample = false;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWSkillTreeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bReady = false;

	UPROPERTY(BlueprintReadOnly)
	int64 Currency = 0;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWSkillTreeNodeView> Nodes;

	UPROPERTY(BlueprintReadOnly)
	FText Status;
};
