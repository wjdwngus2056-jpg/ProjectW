// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WBasicLoadoutWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	if (EquippedMark)
		EquippedMark->SetVisibility(View.bEquipped ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (EquippedText)
	{
		EquippedText->SetText(View.EquippedLabel);
		EquippedText->SetVisibility(View.bEquipped ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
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

void UWBasicSkillSlotWidget::ApplyCooldown(float Remaining, float Duration)
{
	SampledCooldownRemaining = FMath::IsFinite(Remaining) ? FMath::Max(0.0f, Remaining) : 0;
	SampledCooldownDuration = FMath::IsFinite(Duration) ? FMath::Max(0.0f, Duration) : 0;
	CooldownSampledAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0;
	if (!CooldownMaterial)
	{
		if (auto* Image = Cast<UImage>(CooldownShade))
		{
			CooldownMaterial = Image->GetDynamicMaterial();
		}
	}
	RefreshCooldownVisual(SampledCooldownRemaining);
}

void UWBasicSkillSlotWidget::RefreshCooldownVisual(float Remaining)
{
	const bool bActive = Remaining > 0;
	if (CooldownMaterial)
	{
		const float Fraction = bActive && SampledCooldownDuration > 0 ?
			FMath::Clamp(Remaining / SampledCooldownDuration, 0.0f, 1.0f) : 0;
		CooldownMaterial->SetScalarParameterValue(TEXT("Progress"), Fraction);
	}
	if (CooldownShade)
	{
		CooldownShade->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (CooldownText)
	{
		const bool bShowNumber = bActive && SampledCooldownDuration >= CooldownNumberMinDuration;
		CooldownText->SetVisibility(bShowNumber ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const int32 Tenths = !bShowNumber ? 0 : Remaining > 1 ? FMath::CeilToInt(Remaining) * 10 : FMath::CeilToInt(Remaining * 10);
		if (Tenths != DisplayedCooldownTenths)
		{
			DisplayedCooldownTenths = Tenths;
			FNumberFormattingOptions Format;
			Format.SetMinimumFractionalDigits(Remaining <= 1 ? 1 : 0);
			Format.SetMaximumFractionalDigits(Remaining <= 1 ? 1 : 0);
			CooldownText->SetText(bShowNumber ? FText::AsNumber(Tenths / 10.0f, &Format) : FText::GetEmpty());
		}
	}
}

void UWBasicSkillSlotWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (SampledCooldownRemaining <= 0 || !CooldownShade)
	{
		return;
	}

	// 주기 스냅샷 사이의 표시만 월드 시간으로 보간한다. 일시정지 때 마스크도 멈춘다.
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : CooldownSampledAt;
	const float Remaining = FMath::Max(0.0f, SampledCooldownRemaining - static_cast<float>(FMath::Max(0.0, Now - CooldownSampledAt)));
	RefreshCooldownVisual(Remaining);
	if (Remaining <= 0)
	{
		SampledCooldownRemaining = 0;
	}
}

void UWBasicSkillSlotWidget::NativeDestruct()
{
	OnCircleFocusChanged.Broadcast(this, false);
	// 재사용된 슬롯에 이전 술법의 진행 마스크나 숫자를 남기지 않는다.
	bHovered = false;
	bSelected = false;
	SampledCooldownRemaining = SampledCooldownDuration = 0;
	DisplayedCooldownTenths = INDEX_NONE;
	CooldownMaterial = nullptr;
	Super::NativeDestruct();
}

void UWBasicSkillSlotWidget::Clicked()
{
	OnClicked.Broadcast(RequestId);
}

void UWBasicSkillSlotWidget::Hovered()
{
	bHovered = true;
	RefreshHighlight();
	OnCircleFocusChanged.Broadcast(this, true);
}

void UWBasicSkillSlotWidget::Unhovered()
{
	bHovered = false;
	RefreshHighlight();
	OnCircleFocusChanged.Broadcast(this, false);
}

void UWBasicSkillSlotWidget::RefreshHighlight()
{
	// 호버는 잠깐의 반응이고 선택 표식은 별도다. 실제 강화 단계 테두리는 유지한다.
	if (HoverFrame)
		HoverFrame->SetVisibility(bHovered ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UWBasicSkillSlotWidget::SetCircleFocused(bool bFocused)
{
	if (CircleHighlight)
		CircleHighlight->SetVisibility(bFocused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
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
	if (!CircleFocus)
		CircleFocus = NewObject<UWCircleFocusPresenter>(this);
	CircleFocus->Initialize(this, CircleFocusWidgets);
	FName SelectedCircle;
	TargetId = View.TargetId;
	GuidanceText->SetText(View.Guidance);
	PickerTitle->SetText(View.PickerTitle);
	ResultText->SetText(View.Result);
	PickerPanel->SetVisibility(View.bPickerOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (SummaryPanel)
		SummaryPanel->SetVisibility(View.bPickerOpen ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	for (const auto& Value : View.Slots)
		if (auto* SlotWidget = Cast<UWBasicSkillSlotWidget>(GetWidgetFromName(Value.WidgetName)))
		{
			SlotWidget->Apply(Value);
			CircleFocus->RegisterWidget(SlotWidget, Value.CircleId);
			if (Value.bSelected)
				SelectedCircle = Value.CircleId;
		}
	// K는 인벤토리 소유자의 같은 슬롯 사본을 읽기 전용으로 표시한다.
	for (const auto& Value : View.RuneSockets)
	{
		const FName Name(*(TEXT("Socket_") + Value.SlotId.ToString().Replace(TEXT("."), TEXT("_"))));
		if (auto* Socket = Cast<UWItemSlotWidget>(GetWidgetFromName(Name)))
		{
			Socket->bInteractive = false;
			Socket->ApplySnapshot(Value);
			CircleFocus->RegisterWidget(Socket, Value.CircleId);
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
				CircleFocus->RegisterWidget(Row, Value.CircleId);
			}
	}
	CircleFocus->SetSelectedCircle(SelectedCircle);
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

void UWBasicLoadoutWidget::NativeDestruct()
{
	if (CircleFocus)
		CircleFocus->Reset();
	Super::NativeDestruct();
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
