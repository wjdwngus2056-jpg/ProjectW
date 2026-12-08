// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WMissionBoardWidget.h"

#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"

void UWMissionBoardEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ChooseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleChoose);
}

void UWMissionBoardEntryWidget::ApplyOffer(const FWStationMissionOffer& Offer, bool bSelected)
{
	MissionId = Offer.MissionId;
	MissionName->SetText(Offer.DisplayName);
	if (SelectedIndicator)
	{
		SelectedIndicator->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UWMissionBoardEntryWidget::HandleChoose()
{
	if (!MissionId.IsNone())
	{
		OnMissionChosen.Broadcast(MissionId);
	}
}

void UWMissionBoardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestClose);
}

void UWMissionBoardWidget::ApplyOffers(const TArray<FWStationMissionOffer>& Offers, FName SelectedMissionId)
{
	MissionList->ClearChildren();
	if (RejectedMessage)
	{
		RejectedMessage->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (EntryClass && !EntryClass->HasAnyClassFlags(CLASS_Abstract))
	{
		// 목록 컨테이너와 행의 모양은 Widget Blueprint가 정한다. 각 행에는 표시 값만 전달한다.
		for (const FWStationMissionOffer& Offer : Offers)
		{
			if (auto* Entry = CreateWidget<UWMissionBoardEntryWidget>(GetOwningPlayer(), EntryClass))
			{
				Entry->ApplyOffer(Offer, Offer.MissionId == SelectedMissionId);
				Entry->OnMissionChosen.AddUObject(this, &ThisClass::ForwardChoice);
				MissionList->AddChild(Entry);
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("MissionBoard entry Widget Blueprint is missing: %s"), *GetNameSafe(GetClass()));
	}

	if (EmptyMessage)
	{
		EmptyMessage->SetVisibility(MissionList->HasAnyChildren() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UWMissionBoardWidget::ForwardChoice(FName MissionId)
{
	OnMissionChosen.Broadcast(MissionId);
}

void UWMissionBoardWidget::ShowSelectionRejected()
{
	if (RejectedMessage)
	{
		RejectedMessage->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}
