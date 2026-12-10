// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeDefinition.h"
#include "ProjectW/AbilitySystem/Progression/WSkillEquipRequest.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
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
	FText TagText;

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

	UPROPERTY(BlueprintReadOnly)
	FWLearnedSkillDrag Drag;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;

	UPROPERTY(BlueprintReadOnly)
	EWAbilitySlot AllowedSlot = EWAbilitySlot::BasicAttack;
};

/** 장착 슬롯에는 실제 캐릭터가 사용하는 현재 스킬 이름을 값으로 전달한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSkillTreeSlotView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EWAbilitySlot Slot = EWAbilitySlot::BasicAttack;

	UPROPERTY(BlueprintReadOnly)
	FText Label;

	UPROPERTY(BlueprintReadOnly)
	FText AbilityName;

	UPROPERTY(BlueprintReadOnly)
	FName NodeId;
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

	UPROPERTY(BlueprintReadOnly)
	TArray<FWSkillTreeSlotView> Slots;
};
