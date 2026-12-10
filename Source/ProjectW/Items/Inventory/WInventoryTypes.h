// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "ProjectW/Items/Data/WRuneDefinition.h"
#include "WInventoryTypes.generated.h"

/** 실행과 표시가 공유하는 실제 강화석 판정이다. 색이나 연결선에서 규칙을 다시 계산하지 않는다. */
UENUM(BlueprintType)
enum class EWRuneEffectState : uint8
{
	None,
	Stored,
	NoAbility,
	OtherCircle,
	TagMismatch,
	UnsupportedStat,
	Unavailable,
	Active
};

/** 드래그에는 소유자·개체·출발 위치·현재 시도의 값만 담고 판정자에게 전달한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWItemMoveRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid OwnerId;

	UPROPERTY(BlueprintReadOnly)
	FGuid ItemId;

	UPROPERTY(BlueprintReadOnly)
	FGuid AttemptId;

	UPROPERTY(BlueprintReadOnly)
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly)
	FName SourceSlotId;

	UPROPERTY(BlueprintReadOnly)
	FName TargetSlotId;
};

/** UI에 전달하는 슬롯 값 복사본. 객체 참조나 변경 권한을 포함하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWItemSlotView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName SlotId;

	UPROPERTY(BlueprintReadOnly)
	FName CircleId;

	UPROPERTY(BlueprintReadOnly)
	FText Label;

	UPROPERTY(BlueprintReadOnly)
	bool bStorage = false;

	UPROPERTY(BlueprintReadOnly)
	bool bLocked = false;

	UPROPERTY(BlueprintReadOnly)
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly)
	FGuid EquipmentId;

	UPROPERTY(BlueprintReadOnly)
	FText ItemName;

	UPROPERTY(BlueprintReadOnly)
	FText Description;

	UPROPERTY(BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly)
	EWRuneRarity Rarity = EWRuneRarity::None;

	UPROPERTY(BlueprintReadOnly)
	FText RarityText;

	UPROPERTY(BlueprintReadOnly)
	FGameplayTagQuery TargetQuery;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWAbilityStatModifier> Modifiers;

	UPROPERTY(BlueprintReadOnly)
	EWRuneEffectState EffectState = EWRuneEffectState::None;

	UPROPERTY(BlueprintReadOnly)
	FName LinkedAbilityId;

	UPROPERTY(BlueprintReadOnly)
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly)
	FWItemMoveRequest Drag;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWCircleView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName CircleId;

	UPROPERTY(BlueprintReadOnly)
	FText Label;

	UPROPERTY(BlueprintReadOnly)
	bool bUnlocked = false;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWInventoryView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bCanInteract = false;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWItemSlotView> Slots;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWCircleView> Circles;
};
