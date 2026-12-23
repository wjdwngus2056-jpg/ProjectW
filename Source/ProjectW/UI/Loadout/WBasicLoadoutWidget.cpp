// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WBasicLoadoutWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Engine/Texture2D.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"

void UWBasicSkillSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SelectButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Clicked);
	SelectButton->OnHovered.AddUniqueDynamic(this, &ThisClass::Hovered);
	SelectButton->OnUnhovered.AddUniqueDynamic(this, &ThisClass::Unhovered);
}

void UWBasicSkillSlotWidget::Apply(const FWBasicSlotView& View)
{
	RequestId = View.RequestId;
	bSelected = View.bSelected;
	if (SelectionMark)
		SelectionMark->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	auto* IconTexture = View.Icon.LoadSynchronous();
	SkillName->SetText(bShowFullName ? View.Name : FText::FromString(View.Name.ToString().Left(2)));
	SkillName->SetVisibility(!bShowFullName && IconTexture ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	InputKey->SetText(View.Key);
	if (DetailText)
		DetailText->SetText(View.Detail);
	if (SkillIcon)
	{
		SkillIcon->SetBrushFromTexture(IconTexture);
		SkillIcon->SetVisibility(IconTexture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (EnhancementFrame)
		EnhancementFrame->SetThemeRole(View.EnhancementStage >= 2 ? SecondFrameRole : View.EnhancementStage == 1 ? FirstFrameRole : BaseFrameRole);
	SelectButton->SetIsEnabled(View.bEnabled);
	RefreshHighlight();
	WUITheme::SetTooltip(this, FText::Format(WUITheme::Text(TEXT("Tooltip.Named")), View.Name, View.Tooltip));
}

void UWBasicSkillSlotWidget::ApplyCooldown(float Remaining)
{
    // 시전 가능 여부를 결정하지 않고 전달받은 남은 시간만 표시한다.
    if (CooldownText) CooldownText->SetText(Remaining > 0 ? FText::FromString(FString::Printf(TEXT("%.1f"), Remaining)) : FText::GetEmpty());
    if (CooldownShade) CooldownShade->SetVisibility(Remaining > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UWBasicSkillSlotWidget::Clicked()
{
	OnClicked.Broadcast(RequestId);
}

void UWBasicSkillSlotWidget::Hovered()
{
	bHovered = true;
	RefreshHighlight();
}

void UWBasicSkillSlotWidget::Unhovered()
{
	bHovered = false;
	RefreshHighlight();
}

void UWBasicSkillSlotWidget::RefreshHighlight()
{
	// 호버/선택이 끝나도 실제 강화 단계의 테두리는 그대로 남는다.
	if (HoverFrame)
		HoverFrame->SetVisibility(bHovered || bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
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
	if (SummaryPanel)
		SummaryPanel->SetVisibility(View.bPickerOpen ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (const auto& Value : View.Slots)
		if (auto* SlotWidget = Cast<UWBasicSkillSlotWidget>(GetWidgetFromName(Value.WidgetName)))
			SlotWidget->Apply(Value);
	// K는 인벤토리 소유자의 같은 슬롯 사본을 읽기 전용으로 표시한다.
	for (const auto& Value : View.RuneSockets)
	{
		const FName Name(*(TEXT("Socket_") + Value.SlotId.ToString().Replace(TEXT("."), TEXT("_"))));
		if (auto* Socket = Cast<UWItemSlotWidget>(GetWidgetFromName(Name)))
		{
			Socket->bInteractive = false;
			Socket->ApplySnapshot(Value);
		}
	}
	if (SummaryList && SummaryClass)
	{
		SummaryList->ClearChildren();
		for (const auto& Value : View.Summaries)
			if (auto* Row = CreateWidget<UWBasicSkillSlotWidget>(GetOwningPlayer(), SummaryClass))
			{
				Row->Apply(Value);
				Row->OnClicked.AddWeakLambda(this, [this](FName Id) { OnSlotRequested.Broadcast(Id); });
				SummaryList->AddChild(Row);
			}
	}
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
