// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ProjectW/Items/Data/WItemCatalog.h"
#include "WRuneCrafting.generated.h"

PROJECTW_API FText WRuneCraftingText(const FString& Key);

class UStringTable;
struct FWProgressionState;
enum class EWProgressionResult : uint8;

/** 행 ID가 가공법 ID다. 재료·수량·결과는 코드나 화면에 복제하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneCraftingRecipe : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MaterialId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1"))
	int64 MaterialCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ResultRuneId;
};

/** 기존 엘리트의 출처 ID를 지정 미션에서만 교체한다. 원래 테이블/맵을 다시 저장하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneRewardRoute : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SourceProfileId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FDataTableRowHandle Profile;
};

/** 거점 가공 및 보상 연결의 정의 경로. 진행 상태는 LocalPlayer/Pawn이 소유한다. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWRuneCraftingSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> RecipeTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> RewardRouteTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UStringTable> TextTable;
};

/** 저장되는 보유 개체. 장착 효과 ID/실행/미션 개체는 저장하지 않는다. */
USTRUCT()
struct PROJECTW_API FWPermanentRune
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName DefinitionId;

	UPROPERTY(SaveGame)
	FName SlotId;
};

/** 후보 상태에만 적용하는 순수 규칙. 최종 확정/저장과 거점 권한은 진행 소유자가 처리한다. */
class PROJECTW_API FWRuneCraftingRules
{
public:
	bool Initialize(FString& Error);
	bool Validate(const FWProgressionState& State, FString& Error) const;
	bool ValidateMaterials(const TMap<FName, int64>& Materials) const;
	EWProgressionResult Craft(FWProgressionState& Candidate, FName RecipeId) const;
	EWProgressionResult Move(FWProgressionState& Candidate, FGuid ItemId, FName Source, FName Target) const;
	const TMap<FName, FWRuneCraftingRecipe>& GetRecipes() const { return Recipes; }
	const FWResolvedItemDefinition* Find(FName Id) const { return Catalog.Find(Id); }

private:
	bool CanOccupy(FName DefinitionId, FName SlotId) const;
	FWItemCatalog Catalog;
	TMap<FName, FWRuneCraftingRecipe> Recipes;
	TMap<FName, FWItemSlotDefinition> Slots;
	TSet<FName> UnlockedCircles;
};
