// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneCraftingWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/PanelWidget.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Internationalization/StringTable.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"

FWRuneCraftingView WBuildRuneCraftingView(APlayerController* Controller)
{
	FWRuneCraftingView View;
	const auto* Profile = Controller && Controller->GetLocalPlayer() ?
		Controller->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (!Profile || !Profile->IsReady())
	{
		View.RecoveryStatus = WRuneCraftingText(TEXT("Unavailable"));
		return View;
	}
	const auto* Inventory = Controller->GetPawn() ? Controller->GetPawn()->FindComponentByClass<UWInventoryComponent>() : nullptr;
	TArray<FName> Ids;
	TArray<FName> MaterialIds;
	Profile->GetCraftingRules().GetRecipes().GetKeys(Ids);
	Ids.Sort(FNameLexicalLess());
	for (FName Id : Ids)
	{
		const auto& Recipe = Profile->GetCraftingRules().GetRecipes()[Id];
		const auto* Material = Profile->GetCraftingRules().Find(Recipe.MaterialId);
		const auto* Result = Profile->GetCraftingRules().Find(Recipe.ResultRuneId);
		if (!Material || !Result)
			continue;
		FWRuneCraftingRecipeView Item;
		Item.Request.OwnerId = Profile->GetOwnerId();
		Item.Request.Revision = Profile->GetRevision();
		Item.Request.RecipeId = Id;
		Item.Title = Recipe.DisplayName;
		Item.Description = Result->Item.Description;
		Item.Icon = Result->Item.Icon;
		Item.MaterialIcon = Material->Item.Icon;
		MaterialIds.AddUnique(Recipe.MaterialId);
		const int64 Balance = Profile->GetState().RuneMaterials.FindRef(Recipe.MaterialId);
		FFormatNamedArguments Args;
		Args.Add(TEXT("Material"), Material->Item.DisplayName);
		Args.Add(TEXT("Owned"), FText::AsNumber(Balance));
		Args.Add(TEXT("Required"), FText::AsNumber(Recipe.MaterialCount));
		Args.Add(TEXT("Result"), Result->Item.DisplayName);
		Item.Details = FText::Format(WRuneCraftingText(TEXT("Recipe.Details")), Args);
		Item.bCanCraft = Profile->CanEditLoadout() && Balance >= Recipe.MaterialCount && !Profile->HasPendingSettlement();
		View.Recipes.Add(Item);
	}
	// 가공법에 알려진 재료와 실제 잔액/회수 기록만 표시한다. UI용 보유 개체는 만들지 않는다.
	for (const auto& Entry : Profile->GetState().RuneMaterials)
	{
		MaterialIds.AddUnique(Entry.Key);
	}
	if (Inventory)
	{
		for (const auto& Entry : Inventory->GetRecoveredMaterials())
		{
			MaterialIds.AddUnique(Entry.Key);
		}
	}
	MaterialIds.Sort(FNameLexicalLess());
	for (FName Id : MaterialIds)
	{
		const auto* Definition = Profile->GetCraftingRules().Find(Id);
		if (!Definition || !Definition->bMaterial)
		{
			continue;
		}
		FWRuneMaterialView Material;
		Material.MaterialId = Id;
		Material.Name = Definition->Item.DisplayName;
		Material.Icon = Definition->Item.Icon;
		Material.OwnedCount = Profile->GetState().RuneMaterials.FindRef(Id);
		Material.RecoveredCount = Inventory ? Inventory->GetRecoveredMaterials().FindRef(Id) : 0;
		View.Materials.Add(MoveTemp(Material));
	}
	TArray<FText> Lines;
	if (Inventory)
		for (const auto& Entry : Inventory->GetRecoveredMaterials())
		{
			const auto* Material = Profile->GetCraftingRules().Find(Entry.Key);
			FFormatNamedArguments Args;
			Args.Add(TEXT("Material"), Material ? Material->Item.DisplayName : FText::FromName(Entry.Key));
			Args.Add(TEXT("Count"), FText::AsNumber(Entry.Value));
			Lines.Add(FText::Format(WRuneCraftingText(TEXT("Recovery.Pending")), Args));
		}
	if (Profile->HasPendingSettlement())
		Lines.Add(WRuneCraftingText(TEXT("Settlement.Pending")));
	if (Lines.IsEmpty())
		Lines.Add(WRuneCraftingText(Profile->CanEditLoadout() ? TEXT("Station.Help") : TEXT("Mission.Help")));
	View.RecoveryStatus = FText::Join(FText::FromString(TEXT("\n")), Lines);
	View.bCanSettle = Profile->CanEditLoadout() && Profile->HasPendingSettlement();
	return View;
}

void UWRuneMaterialWidget::Apply(const FWRuneMaterialView& Value)
{
	MaterialIcon->SetBrushFromTexture(Value.Icon.LoadSynchronous(), false);
	const FText Owned = FText::AsNumber(Value.OwnedCount);
	const FText Recovered = FText::AsNumber(Value.RecoveredCount);
	// 현장 회수분을 영구 보유 수량에 합치지 않아 가공 가능 잔액과 혼동하지 않게 한다.
	MaterialCount->SetText(Value.RecoveredCount > 0 ?
		FText::Format(WRuneCraftingText(TEXT("Material.CountWithRecovery")), Owned, Recovered) : Owned);
	WUITheme::SetTooltip(this, FText::Format(WRuneCraftingText(TEXT("Material.Tooltip")), Value.Name, Owned, Recovered));
}

void UWRuneCraftingRecipeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (CraftButton)
		CraftButton->OnClicked.AddDynamic(this, &ThisClass::Craft);
}

void UWRuneCraftingRecipeWidget::Apply(const FWRuneCraftingRecipeView& Value)
{
	Request = Value.Request;
	WUITheme::SetTooltip(this, FText::FromString(Value.Title.ToString() + TEXT("\n") + Value.Description.ToString() + TEXT("\n") + Value.Details.ToString()));
	if (RecipeTitle)
		RecipeTitle->SetText(Value.Title);
	if (RecipeDetails)
		RecipeDetails->SetText(Value.Details);
	if (ResultDescription)
		ResultDescription->SetText(Value.Description);
	if (ResultIcon)
		ResultIcon->SetBrushFromTexture(Value.Icon.LoadSynchronous(), false);
	if (MaterialIcon)
		MaterialIcon->SetBrushFromTexture(Value.MaterialIcon.LoadSynchronous(), false);
	if (CraftButton)
		CraftButton->SetIsEnabled(Value.bCanCraft);
}

void UWRuneCraftingRecipeWidget::Craft()
{
	// 저장 알림이 목록을 교체해도 요청 값과 위젯 수명 중 권한을 혼동하지 않는다.
	const auto Copy = Request;
	OnCraftRequested.Broadcast(Copy);
}

void UWRuneCraftingPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (SettleButton)
		SettleButton->OnClicked.AddDynamic(this, &ThisClass::Settle);
}

void UWRuneCraftingPanelWidget::Apply(const FWRuneCraftingView& Value)
{
	// 빈 구획은 설명 한 줄로 표시하고, 정산 요청은 실제 대기 중인 경우에만 노출한다.
	if (EmptyMaterials)
		EmptyMaterials->SetVisibility(Value.Materials.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (EmptyRecipes)
		EmptyRecipes->SetVisibility(Value.Recipes.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (MaterialList)
	{
		MaterialList->ClearChildren();
		if (MaterialClass)
		{
			for (const auto& Material : Value.Materials)
			{
				if (auto* Card = CreateWidget<UWRuneMaterialWidget>(GetOwningPlayer(), MaterialClass))
				{
					Card->Apply(Material);
					MaterialList->AddChild(Card);
				}
			}
		}
	}
	if (RecoveryStatus)
		RecoveryStatus->SetText(Value.RecoveryStatus);
	if (SettleButton)
	{
		SettleButton->SetIsEnabled(Value.bCanSettle);
		SettleButton->SetVisibility(Value.bCanSettle ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (!RecipeList || !RecipeClass)
		return;
	RecipeList->ClearChildren();
	for (const auto& Recipe : Value.Recipes)
	{
		auto* Card = CreateWidget<UWRuneCraftingRecipeWidget>(GetOwningPlayer(), RecipeClass);
		Card->Apply(Recipe);
		Card->OnCraftRequested.AddWeakLambda(this, [this](const auto& Request) { OnCraftRequested.Broadcast(Request); });
		RecipeList->AddChildToVerticalBox(Card);
	}
}

void UWRuneCraftingPanelWidget::ShowResult(const FText& Text)
{
	if (RequestStatus)
		RequestStatus->SetText(Text);
}

void UWRuneCraftingPanelWidget::Settle()
{
	OnSettleRequested.Broadcast();
}
