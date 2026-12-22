// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneRewardWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "Engine/Texture2D.h"

void UWRuneRewardCardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ChooseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Choose);
}

void UWRuneRewardCardWidget::ApplyCard(const FWRuneRewardCardView& View)
{
	RuneId = View.RuneId;
	RuneName->SetText(View.Name);
	RarityText->SetText(View.Rarity);
	DescriptionText->SetText(View.Description);
	ConditionsText->SetText(View.Conditions);
	EffectsText->SetText(View.Effects);
	CompatibleSkillsText->SetText(View.CompatibleSkills);
	RuneIcon->SetBrushFromTexture(View.Icon.LoadSynchronous());
    RuneIcon->SetVisibility(View.Icon.IsNull() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    WUITheme::SetTooltip(this, FText::FromString(View.Name.ToString() + TEXT("\n") + View.Description.ToString() + TEXT("\n") + View.Effects.ToString() + TEXT("\n") + View.Conditions.ToString() + TEXT("\n") + View.CompatibleSkills.ToString()));
}

void UWRuneRewardCardWidget::Choose()
{
	if (!RuneId.IsNone())
		OnChosen.Broadcast(RuneId);
}

void UWRuneRewardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestClose);
}

void UWRuneRewardWidget::ApplyCards(const TArray<FWRuneRewardCardView>& Cards)
{
	CandidateList->ClearChildren();
	InventoryFullMessage->SetVisibility(ESlateVisibility::Collapsed);
	if (!CardClass)
	{
		UE_LOG(LogTemp, Error, TEXT("RuneReward card Widget Blueprint missing"));
		RequestClose();
		return;
	}
	for (const auto& View : Cards)
	{
		if (auto* Card = CreateWidget<UWRuneRewardCardWidget>(GetOwningPlayer(), CardClass))
		{
			Card->ApplyCard(View);
			Card->OnChosen.AddUObject(this, &ThisClass::Choose);
			CandidateList->AddChild(Card);
		}
	}
}

void UWRuneRewardWidget::ShowInventoryFull()
{
	InventoryFullMessage->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UWRuneRewardWidget::Choose(FName RuneId)
{
	OnChosen.Broadcast(RuneId);
}
