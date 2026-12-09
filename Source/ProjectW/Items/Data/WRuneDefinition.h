// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "ProjectW/AbilitySystem/Modifiers/WAbilityStats.h"
#include "WRuneDefinition.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EWRuneRarity : uint8
{
	None UMETA(DisplayName=""),
	Common UMETA(DisplayName="일반"),
	Rare UMETA(DisplayName="희귀"),
	Epic UMETA(DisplayName="영웅"),
	Legendary UMETA(DisplayName="전설")
};

/** 네 등급 테이블의 공통 행. 행 이름이 전역 ID이고 등급은 등록한 테이블에서 결정한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	/** 에디터의 태그 쿼리 편집기로 All / Any / None 조합을 편집한다. 빈 조건은 거부한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagQuery TargetQuery;

	/** 대상 술법이 목록의 모든 스탯을 실제로 지원해야 강화석 전체를 적용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWAbilityStatModifier> Modifiers;
};
