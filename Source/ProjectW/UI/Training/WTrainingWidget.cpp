// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTrainingWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UWTrainingNodeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	TrainButton->OnClicked.AddDynamic(this, &ThisClass::Train);
}

void UWTrainingNodeWidget::Apply(const FWTrainingNodeView& View)
{
	Request = View.Request;
	WUITheme::SetTooltip(this, FText::FromString(View.Description.ToString() + TEXT("\n") + View.Effects.ToString()));
	NodeName->SetText(View.Name);
	Description->SetText(View.Description);
	CostAndPrerequisites->SetText(View.CostAndPrerequisites);
	Effects->SetText(View.Effects);
	Status->SetText(View.Status);
	TrainButton->SetIsEnabled(View.bCanTrain);
}

void UWTrainingNodeWidget::Train()
{
	// 거래 알림이 카드를 교체할 수 있으므로 요청을 값으로 복사한다.
	const auto Copy = Request;
	OnTrainRequested.Broadcast(Copy);
}

void UWTrainingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::Close);
}

void UWTrainingWidget::Close()
{
	RequestClose();
}

void UWTrainingWidget::Apply(const FWTrainingView& View)
{
	NpcName->SetText(View.Name);
	NpcDescription->SetText(View.Description);
	Balance->SetText(View.Balance);
	CurrentBenefits->SetText(View.CurrentBenefits);
	NodeList->ClearChildren();
	if (!NodeClass)
		return;
	for (const auto& Item : View.Nodes)
	{
		auto* Card = CreateWidget<UWTrainingNodeWidget>(GetOwningPlayer(), NodeClass);
		if (!Card)
			continue;
		Card->Apply(Item);
		Card->OnTrainRequested.AddWeakLambda(this, [this](const auto& Value) { OnTrainRequested.Broadcast(Value); });
		NodeList->AddChildToVerticalBox(Card);
	}
}

void UWTrainingWidget::ShowResult(const FText& Message)
{
	RequestStatus->SetText(Message);
}
