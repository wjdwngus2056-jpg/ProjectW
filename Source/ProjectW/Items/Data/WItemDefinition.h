// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "WRuneDefinition.h"
#include "WItemDefinition.generated.h"

UENUM(BlueprintType)
enum class EWItemLifetime : uint8
{
	Mission,
	Owner
};

/** 행 이름은 콘텐츠 정의 ID다. 개별 보유·장착 상태는 인벤토리에만 둔다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWItemDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWItemLifetime Lifetime = EWItemLifetime::Mission;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer ItemTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer CompatibleSlotTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer RequiredAbilityTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag RequiredFeature;

	/** 구형 DT_Items 호환 전용. 신규 강화석은 FWRuneDefinition의 보정 목록을 쓴다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SuppressionBonus = 0;
};

/** 보관칸·무기/장비 자리·써클 소켓 모두 같은 안정적인 슬롯 ID를 사용한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWItemSlotDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bStorage = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag SlotType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer RequiredItemTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName CircleId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bInitiallyLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DisplayOrder = 0;
};

/** 써클 ID와 술법 ID의 관계. 화면 반지름과 입력 키를 판정에 사용하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWCircleDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> AbilityIds;

	/** 입력과 독립적인 스킬 자리. AbilityIds는 이전 에셋 호환용이며 효과 판정에는 쓰지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SkillSlotId;

	/** 기존 기본 제공 술법을 새 저장 형식으로 옮길 때만 사용하는 검증용 구성이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName InitialNodeId;

	/** 구형 슬롯 저장의 암묵적 기본 장착만 보존한다. 새 진행에 무료로 지급하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName LegacyInitialNodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bInitiallyUnlocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DisplayOrder = 0;
};

/** 추가 강화석 테이블도 기존 네 등급과 같은 검증/조회 공간을 사용한다. */
USTRUCT()
struct PROJECTW_API FWRuneTableSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TSoftObjectPtr<UDataTable> Table;

	UPROPERTY(EditAnywhere)
	EWRuneRarity Rarity = EWRuneRarity::Common;

	UPROPERTY(EditAnywhere)
	EWItemLifetime Lifetime = EWItemLifetime::Owner;
};

/** 콘텐츠 위치와 명시적인 개발 지급 목록만 설정한다. 저장/진행도 소유자가 아니다. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWItemSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> ItemTable;

	/** 미가공 재료는 장착 기능이 없는 별도 정의다. */
	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> MaterialTable;

	UPROPERTY(Config, EditAnywhere)
	TArray<FWRuneTableSource> AdditionalRuneTables;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> CommonRuneTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> RareRuneTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> EpicRuneTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> LegendaryRuneTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> SlotTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> CircleTable;

	UPROPERTY(Config, EditAnywhere)
	TArray<FName> DevelopmentMissionGrants;
};
