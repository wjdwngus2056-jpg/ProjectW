// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WInventoryWidget.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "WEnhancementPresentation.h"

namespace
{
	// Unity 빌드에서 다른 화면의 보조 함수와 충돌하지 않도록 인벤토리 전용 이름을 사용한다.
	UTextBlock* CreateInventoryLabel(UWidgetTree* Tree, const FString& Value, int32 Size)
	{
		auto* Label = Tree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Value));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Label->SetAutoWrapText(true);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}

	void PlaceInventoryWidget(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
	{
		auto* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
	}
}

void UWItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 아이템의 표시 계층은 저장된 UMG Designer만 사용한다.
}

void UWItemSlotWidget::ApplySnapshot(const FWItemSlotView& Value)
{
	Snapshot = Value;
	const bool bOccupied = Value.Drag.ItemId.IsValid();
	if (Label)
		Label->SetText(Value.Label);
	if (ItemName)
		ItemName->SetText(Value.ItemName);
	if (RarityLabel)
		RarityLabel->SetText(Value.RarityText);
	if (EmptyLabel)
		EmptyLabel->SetVisibility(!bOccupied && !Value.bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (LockedLabel)
		LockedLabel->SetVisibility(Value.bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (ItemIcon)
	{
		// 작은 UI 텍스처만 표시 시 확보한다. 교체/빈 칸은 이전 브러시를 반드시 지운다.
		auto* Texture = bOccupied ? Value.Icon.LoadSynchronous() : nullptr;
		ItemIcon->SetBrushFromTexture(Texture, false);
		ItemIcon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Frame)
		Frame->SetBrushColor(Value.bLocked ? FLinearColor(0.09f, 0.09f, 0.11f) :
			Value.Drag.ItemId.IsValid() ? Value.Color * FLinearColor(0.3f, 0.3f, 0.3f, 1) : FLinearColor(0.06f, 0.14f, 0.18f));
	if (TagLabel)
		TagLabel->SetText(WEnhancementPresentation::Query(Value.TargetQuery));
	if (EffectStateLabel)
		EffectStateLabel->SetText(WEnhancementPresentation::State(Value.EffectState));
	if (ActiveMark)
		ActiveMark->SetVisibility(Value.EffectState == EWRuneEffectState::Active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetToolTipText(WEnhancementPresentation::RuneTooltip(Value));
	OnSnapshotChanged(Snapshot);
}

FReply UWItemSlotWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bInteractive && Snapshot.Drag.ItemId.IsValid() && !Snapshot.bLocked && Event.GetEffectingButton() == EKeys::LeftMouseButton)
		return UWidgetBlueprintLibrary::DetectDragIfPressed(Event, this, EKeys::LeftMouseButton).NativeReply;
	return FReply::Handled();
}

void UWItemSlotWidget::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation)
{
	if (!bInteractive || !Snapshot.Drag.ItemId.IsValid() || Snapshot.bLocked)
		return;
	auto* Drag = NewObject<UWItemDragOperation>(this);
	Drag->Request = Snapshot.Drag;
	Drag->EligibleTargets = Snapshot.EligibleTargets;
	// 원래 슬롯을 이동/삭제하지 않는다. 취소·범위 밖 드롭에는 스냅샷과 보유 상태가 그대로 남는다.
	auto* Visual = CreateWidget<UWItemSlotWidget>(GetOwningPlayer(), GetClass());
	Visual->ApplySnapshot(Snapshot);
	Visual->SetDesiredSizeInViewport(FVector2D(140, 90));
	Visual->SetVisibility(ESlateVisibility::HitTestInvisible);
	Drag->DefaultDragVisual = Visual;
	Drag->Pivot = EDragPivot::CenterCenter;
	Operation = Drag;
	OnDragStarted.Broadcast(Drag);
}

bool UWItemSlotWidget::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	if (const auto* Drag = Cast<UWItemDragOperation>(Operation); bInteractive && Drag && Drag->EligibleTargets.Contains(Snapshot.SlotId))
	{
		FWItemMoveRequest Request = Drag->Request;
		Request.TargetSlotId = Snapshot.SlotId;
		OnMoveRequested.Broadcast(Request);
		return true;
	}
	return false;
}

int32 UWCircleDiagram::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bParentEnabled);
	for (int32 Circle = 0; Circle < CircleCount; ++Circle)
	{
		TArray<FVector2D> Points;
		const float Radius = CircleCount == 1 ? 120 : 120 + Circle * 90.0f / FMath::Max(1, CircleCount - 1);
		for (int32 Step = 0; Step <= 96; ++Step)
		{
			const float Angle = 2 * PI * Step / 96;
			Points.Add(FVector2D(260 + FMath::Cos(Angle) * Radius, 260 + FMath::Sin(Angle) * Radius));
		}
		FSlateDrawElement::MakeLines(Elements, Base + 1, Geometry.ToPaintGeometry(), Points,
			ESlateDrawEffect::None, FLinearColor(0.23f, 0.55f, 0.59f), true, 2);
	}
	return Base + 1;
}

void UWInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!RightPanel)
		return;
	bNativeLayout = true;
	SetHeader(TEXT("소방군 · 강화석 인벤토리 [I]"));
	OnRuneMove.AddUObject(this, &ThisClass::RequestMove);
	auto* StorageLabel = CreateInventoryLabel(WidgetTree, TEXT("보관함 · 강화를 구성할 서클 소켓으로 끌어 놓으세요."), 22);
	PlaceInventoryWidget(RightPanel, StorageLabel, {0, 0}, {770, 65});
	SlotCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	PlaceInventoryWidget(RightPanel, SlotCanvas, {0, 76}, {790, 390});
	StatusText = CreateInventoryLabel(WidgetTree, TEXT("빈 보관칸으로 끌어 해제 · 찬 슬롯은 먼저 비워 주세요."), 17);
	PlaceInventoryWidget(RightPanel, StatusText, {0, 468}, {780, 86});
}

void UWInventoryWidget::AddSlot(const FWItemSlotView& Value, FVector2D Position, FVector2D Size)
{
	auto* SlotWidget = CreateItemSlot();
	if (!SlotWidget)
		return;
	SlotWidget->ApplySnapshot(Value);
	RegisterItemSlot(SlotWidget, Value);
	PlaceInventoryWidget(SlotCanvas, SlotWidget, Position, Size);
}

void UWInventoryWidget::ApplySnapshot(const FWInventoryView& Value)
{
	Snapshot = Value;
	if (bNativeLayout && SlotCanvas)
	{
		SlotCanvas->ClearChildren();
		int32 Bag = 0;
		int32 Equipment = 0;
		for (const auto& SlotValue : Value.Slots)
		{
			if (SlotValue.bStorage)
			{
				AddSlot(SlotValue, {(Bag % 3) * 252.0f, (Bag / 3) * 119.0f}, {236, 105});
				++Bag;
			}
			else if (SlotValue.CircleId.IsNone())
			{
				AddSlot(SlotValue, {(Equipment % 3) * 252.0f, 250.0f + (Equipment / 3) * 90}, {236, 80});
				++Equipment;
			}
		}
		SlotCanvas->SetIsEnabled(Value.bCanInteract);
	}
	OnSnapshotChanged(Snapshot);
}

void UWInventoryWidget::RequestMove(const FWItemMoveRequest& Request)
{
	OnMoveRequested.Broadcast(Request);
}

void UWInventoryWidget::ShowRequestResult(const FText& Reason)
{
	if (StatusText)
		StatusText->SetText(Reason.IsEmpty() ? FText::FromString(TEXT("이동했습니다. [I] 또는 [Esc] 닫기")) : Reason);
}
