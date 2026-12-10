// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "WEnhancementPresentation.generated.h"

class UStringTable;
class UWAbility;

/** 태그 ID와 플레이어용 이름의 공용 사전. 술법·강화석에 한글 이름을 중복 작성하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWGameplayTagDisplay : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;
};

UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWEnhancementUISettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> TagDisplayTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UStringTable> TextTable;
};

/** 도메인의 값만 표시 문구로 바꾼다. 태그 일치·장착·실행 승인은 하지 않는다. */
namespace WEnhancementPresentation
{
	PROJECTW_API FText Text(const FString& Key);
	PROJECTW_API FText Tags(const FGameplayTagContainer& Tags);
	PROJECTW_API FText Query(const FGameplayTagQuery& Query);
	PROJECTW_API FText Stats(const TArray<EWAbilityStat>& Stats);
	PROJECTW_API FText Modifiers(const TArray<FWAbilityStatModifier>& Modifiers);
	PROJECTW_API FText State(EWRuneEffectState State);
	PROJECTW_API FText RuneTooltip(const FWItemSlotView& Item);
	PROJECTW_API FText SkillTooltip(const UWAbility& Ability, const FText& Description);
}
