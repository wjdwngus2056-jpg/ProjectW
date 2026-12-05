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
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	UTextBlock* Text(UWidgetTree* Tree, const FString& Value, int32 Size)
	{
		auto* Label = Tree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Value));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Label->SetAutoWrapText(true);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}

	void Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
	{
		auto* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
	}
}

void UWItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree->RootWidget)
	{
		Frame = WidgetTree->ConstructWidget<UBorder>();
		Frame->SetPadding(FMargin(6));
		Label = Text(WidgetTree, TEXT(""), 14);
		Label->SetJustification(ETextJustify::Center);
		Frame->SetContent(Label);
		WidgetTree->RootWidget = Frame;
	}
}

void UWItemSlotWidget::ApplySnapshot(const FWItemSlotView& Value)
{
	Snapshot = Value;
	if (Label)
		Label->SetText(FText::FromString(Value.Label.ToString() + TEXT("\n") +
			(Value.bLocked ? TEXT("잠김") : Value.Drag.ItemId.IsValid() ? Value.ItemName.ToString() : TEXT("비어 있음"))));
	if (Frame)
		Frame->SetBrushColor(Value.bLocked ? FLinearColor(0.09f, 0.09f, 0.11f) :
			Value.Drag.ItemId.IsValid() ? Value.Color * FLinearColor(0.3f, 0.3f, 0.3f, 1) : FLinearColor(0.06f, 0.14f, 0.18f));
	SetToolTipText(Value.Description);
	OnSnapshotChanged(Snapshot);
}

FReply UWItemSlotWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Snapshot.Drag.ItemId.IsValid() && !Snapshot.bLocked && Event.GetEffectingButton() == EKeys::LeftMouseButton)
		return UWidgetBlueprintLibrary::DetectDragIfPressed(Event, this, EKeys::LeftMouseButton).NativeReply;
	return FReply::Handled();
}

void UWItemSlotWidget::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation)
{
	if (!Snapshot.Drag.ItemId.IsValid() || Snapshot.bLocked)
		return;
	auto* Drag = NewObject<UWItemDragOperation>(this);
	Drag->Request = Snapshot.Drag;
	// 원래 슬롯을 이동/삭제하지 않는다. 취소·범위 밖 드롭에는 스냅샷과 보유 상태가 그대로 남는다.
	auto* Visual = CreateWidget<UWItemSlotWidget>(GetOwningPlayer());
	Visual->ApplySnapshot(Snapshot);
	Visual->SetDesiredSizeInViewport(FVector2D(140, 90));
	Visual->SetVisibility(ESlateVisibility::HitTestInvisible);
	Drag->DefaultDragVisual = Visual;
	Drag->Pivot = EDragPivot::CenterCenter;
	Operation = Drag;
}

bool UWItemSlotWidget::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	if (const auto* Drag = Cast<UWItemDragOperation>(Operation))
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
	if (WidgetTree->RootWidget)
		return;
	bNativeLayout = true;
	// 등록 UMG 안의 교체용 테스트 배치다. 화면 밖 디버그 창이나 별도 전역 UI를 만들지 않는다.
	auto* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(FLinearColor(0.008f, 0.016f, 0.025f, 0.97f));
	WidgetTree->RootWidget = Shade;
	auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Shade->SetContent(Scale);
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1120);
	Size->SetHeightOverride(720);
	Scale->SetContent(Size);
	auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	Size->SetContent(Canvas);
	Place(Canvas, Text(WidgetTree, TEXT("소방군  /  강화석 · 써클"), 28), {30, 20}, {800, 44});
	Place(Canvas, Text(WidgetTree, TEXT("강화석을 끌어 소켓에 장착  ·  빈 보관칸으로 끌어 해제"), 18), {30, 64}, {950, 34});
	Place(Canvas, Text(WidgetTree, TEXT("보관함"), 22), {610, 116}, {450, 36});
	Place(Canvas, Text(WidgetTree, TEXT("개발용 샘플 지급 · 미션 종료 시 정리\n같은 써클 · 대상 태그 · 지원 기능 확인\n찬 슬롯은 거부 · 빈 칸으로 먼저 해제"), 17), {610, 500}, {470, 85});
	Place(Canvas, Text(WidgetTree, TEXT("테스트용 임시 UI\n써클·소켓 수, 해금과 수치는 작은 테스트 정의이며 최종 기획이 아닙니다."), 15), {30, 638}, {1030, 52});
	StatusText = Text(WidgetTree, TEXT("[I] 또는 [Esc] 닫기 · 아이템 위에 커서를 올려 설명 확인"), 17);
	Place(Canvas, StatusText, {30, 594}, {1040, 40});
	auto* Close = WidgetTree->ConstructWidget<UButton>();
	Close->SetContent(Text(WidgetTree, TEXT("닫기"), 18));
	Close->OnClicked.AddDynamic(this, &ThisClass::RequestClose);
	Place(Canvas, Close, {1000, 22}, {85, 38});
	SlotCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	Place(Canvas, SlotCanvas, {0, 100}, {1120, 490});
}

void UWInventoryWidget::AddSlot(const FWItemSlotView& Value, FVector2D Position, FVector2D Size)
{
	auto* SlotWidget = CreateWidget<UWItemSlotWidget>(GetOwningPlayer());
	SlotWidget->ApplySnapshot(Value);
	SlotWidget->OnMoveRequested.AddDynamic(this, &ThisClass::RequestMove);
	Place(SlotCanvas, SlotWidget, Position, Size);
}

void UWInventoryWidget::ApplySnapshot(const FWInventoryView& Value)
{
	Snapshot = Value;
	if (bNativeLayout && SlotCanvas)
	{
		SlotCanvas->ClearChildren();
		auto* Diagram = CreateWidget<UWCircleDiagram>(GetOwningPlayer());
		Diagram->CircleCount = Value.Circles.Num();
		Diagram->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(SlotCanvas, Diagram, {0, -20}, {520, 520});
		auto* Heart = Text(WidgetTree, TEXT("심장"), 24);
		Heart->SetColorAndOpacity(FSlateColor(FLinearColor(1, 0.35f, 0.35f)));
		Place(SlotCanvas, Heart, {233, 220}, {90, 44});
		int32 Bag = 0;
		int32 Equipment = 0;
		for (const auto& SlotValue : Value.Slots)
		{
			if (SlotValue.bStorage)
			{
				AddSlot(SlotValue, {610.0f + (Bag % 3) * 152, 62.0f + (Bag / 3) * 119}, {140, 105});
				++Bag;
			}
			else if (SlotValue.CircleId.IsNone())
			{
				AddSlot(SlotValue, {610.0f + (Equipment % 3) * 152, 300.0f + (Equipment / 3) * 90}, {140, 80});
				++Equipment;
			}
		}
		for (int32 Index = 0; Index < Value.Circles.Num(); ++Index)
		{
			const auto& Circle = Value.Circles[Index];
			TArray<FWItemSlotView> Sockets = Value.Slots.FilterByPredicate([&Circle](const FWItemSlotView& SlotValue) { return SlotValue.CircleId == Circle.CircleId && !SlotValue.bStorage; });
			const float Radius = Value.Circles.Num() == 1 ? 120 : 120 + Index * 90.0f / FMath::Max(1, Value.Circles.Num() - 1);
			for (int32 Socket = 0; Socket < Sockets.Num(); ++Socket)
			{
				const float Angle = -PI / 2 + 2 * PI * Socket / FMath::Max(1, Sockets.Num());
				AddSlot(Sockets[Socket], {260 + FMath::Cos(Angle) * Radius - 53, 240 + FMath::Sin(Angle) * Radius - 36}, {106, 72});
			}
			Place(SlotCanvas, Text(WidgetTree, Circle.Label.ToString() + (Circle.bUnlocked ? TEXT("") : TEXT(" (잠김)")), 16),
				{32.0f, 436.0f + Index * 24}, {500, 25});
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
