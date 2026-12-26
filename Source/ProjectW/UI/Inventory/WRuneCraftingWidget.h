// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Blueprint/UserWidget.h"
#include "WRuneCraftingWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class UPanelWidget;
class UImage;
class UTexture2D;
class APlayerController;

/** 가공 요청은 화면을 만들 때의 소유자/세대를 포함한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneCraftingRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid OwnerId;

	UPROPERTY(BlueprintReadOnly)
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly)
	FName RecipeId;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneCraftingRecipeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FWRuneCraftingRequest Request;

	UPROPERTY(BlueprintReadOnly)
	FText Title;

	UPROPERTY(BlueprintReadOnly)
	FText Details;

	UPROPERTY(BlueprintReadOnly)
	FText Description;

	UPROPERTY(BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> MaterialIcon;

	UPROPERTY(BlueprintReadOnly)
	bool bCanCraft = false;
};

/** 미가공은 보관 슬롯이 아닌 기존 재료 잔액이다. 소유/현장 회수 수량을 구분해 전달한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneMaterialView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName MaterialId;

	UPROPERTY(BlueprintReadOnly)
	FText Name;

	UPROPERTY(BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly)
	int64 OwnedCount = 0;

	UPROPERTY(BlueprintReadOnly)
	int64 RecoveredCount = 0;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneCraftingView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	TArray<FWRuneCraftingRecipeView> Recipes;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWRuneMaterialView> Materials;

	UPROPERTY(BlueprintReadOnly)
	FText RecoveryStatus;

	UPROPERTY(BlueprintReadOnly)
	bool bCanSettle = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FWRuneCraftRequested, const FWRuneCraftingRequest&);
DECLARE_MULTICAST_DELEGATE(FWRuneSettleRequested);

/** 브리지만 현재 도메인 값을 읽어 표시 스냅샷을 만든다. */
PROJECTW_API FWRuneCraftingView WBuildRuneCraftingView(APlayerController* Controller);

/** 미가공 아이콘과 실제 잔액을 표시한다. 장착·드래그·가공 판정은 제공하지 않는다. */
UCLASS(Blueprintable)
class PROJECTW_API UWRuneMaterialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWRuneMaterialView& Value);

protected:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> MaterialIcon;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> MaterialCount;
};

/** Designer 카드의 표시 연결점. 규칙/저장 없이 선택한 요청 값만 전달한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWRuneCraftingRecipeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWRuneCraftingRecipeView& Value);
	FWRuneCraftRequested OnCraftRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION()
	void Craft();

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UButton> CraftButton;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> RecipeTitle;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> RecipeDetails;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ResultDescription;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> ResultIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> MaterialIcon;

private:
	FWRuneCraftingRequest Request;
};

/** 가공 스냅샷의 목록·빈 상태·요청을 연결한다. 배치와 정적 문구는 저장된 Designer가 소유한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWRuneCraftingPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWRuneCraftingView& Value);
	void ShowResult(const FText& Text);
	FWRuneCraftRequested OnCraftRequested;
	FWRuneSettleRequested OnSettleRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION()
	void Settle();

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UWRuneCraftingRecipeWidget> RecipeClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UWRuneMaterialWidget> MaterialClass;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UPanelWidget> MaterialList;

	/** 실제 목록이 비었을 때만 표시하는 안내이며 보유 재료나 가공법을 임의로 만들지 않는다. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMaterials;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptyRecipes;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UVerticalBox> RecipeList;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> RecoveryStatus;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> RequestStatus;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UButton> SettleButton;
};
