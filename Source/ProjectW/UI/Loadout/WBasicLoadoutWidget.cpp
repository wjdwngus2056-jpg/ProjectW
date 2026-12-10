// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WBasicLoadoutWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Engine/Texture2D.h"

void UWBasicSkillSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SelectButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Clicked);
}

void UWBasicSkillSlotWidget::Apply(const FWBasicSlotView& View)
{
	RequestId = View.RequestId;
	SkillName->SetText(View.Name);
	InputKey->SetText(View.Key);
	if (DetailText)
		DetailText->SetText(View.Detail);
	if (SkillIcon)
	{
		SkillIcon->SetBrushFromTexture(View.Icon.LoadSynchronous());
		SkillIcon->SetVisibility(View.Icon.IsNull() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	SelectButton->SetIsEnabled(View.bEnabled);
	SetToolTipText(View.Tooltip);
}

void UWBasicSkillSlotWidget::Clicked()
{
	OnClicked.Broadcast(RequestId);
}

void UWBasicLoadoutWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestClose);
	PickerCloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ClosePicker);
	// Designer의 다섯 연결점을 사용한다. 좌표·크기·정적 표시는 코드에서 만들지 않는다.
	for (const TCHAR* Name : { TEXT("Circle1Slot"), TEXT("Circle2Slot"), TEXT("Circle3Slot"), TEXT("Circle4Slot"), TEXT("ScoutSlot") })
		if (auto* SlotWidget = Cast<UWBasicSkillSlotWidget>(GetWidgetFromName(Name)))
			SlotWidget->OnClicked.AddWeakLambda(this, [this](FName Id) { OnSlotRequested.Broadcast(Id); });
}

void UWBasicLoadoutWidget::Apply(const FWBasicLoadoutView& View)
{
	TargetId = View.TargetId;
	GuidanceText->SetText(View.Guidance);
	PickerTitle->SetText(View.PickerTitle);
	ResultText->SetText(View.Result);
	PickerPanel->SetVisibility(View.bPickerOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	for (const auto& Value : View.Slots)
		if (auto* SlotWidget = Cast<UWBasicSkillSlotWidget>(GetWidgetFromName(Value.WidgetName)))
			SlotWidget->Apply(Value);
	CandidateList->ClearChildren();
	if (!CandidateClass)
		return;
	for (const auto& Value : View.Candidates)
		if (auto* Card = CreateWidget<UWBasicSkillSlotWidget>(GetOwningPlayer(), CandidateClass))
		{
			Card->Apply(Value);
			Card->OnClicked.AddUObject(this, &ThisClass::Choose);
			CandidateList->AddChild(Card);
		}
}

void UWBasicLoadoutWidget::Choose(FName BasicId)
{
	OnBasicRequested.Broadcast(TargetId, BasicId);
}

void UWBasicLoadoutWidget::ClosePicker()
{
	OnSlotRequested.Broadcast(NAME_None);
}

FReply UWBasicLoadoutWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::K)
	{
		RequestClose();
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Escape && !TargetId.IsNone())
	{
		ClosePicker();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
