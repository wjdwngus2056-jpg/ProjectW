// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WInventoryWidget.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "ProjectW/UI/Theme/WUITheme.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "WEnhancementPresentation.h"
#include "WRuneCraftingWidget.h"
#include "ProjectW/Items/Crafting/WRuneCrafting.h"

void UWItemSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 아이템의 표시 계층은 저장된 UMG Designer만 사용한다.
}

void UWItemSlotWidget::ApplySnapshot(const FWItemSlotView& Value)
{
	Snapshot = Value;
	if (DropHighlight)
		DropHighlight->SetVisibility(ESlateVisibility::Collapsed);
	const bool bOccupied = Value.Drag.ItemId.IsValid();
	// 빈 소켓의 작은 홈과 장착된 소켓의 전체 테두리를 독립된 Designer 레이어로 교체한다.
	if (EmptySurface)
		EmptySurface->SetVisibility(bOccupied ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (OccupiedSurface)
		OccupiedSurface->SetVisibility(bOccupied ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Label)
		Label->SetText(Value.Label);
	if (ItemName)
		ItemName->SetText(FText::FromString(Value.ItemName.ToString().Left(2)));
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
    // 보관칸과 써클 소켓은 같은 드래그 계약을 쓰되 시각 역할은 구분한다.
    if (auto* Skin = Cast<UWThemeBorder>(Frame))
    {
        const bool bSocket = !Value.bStorage && !Value.CircleId.IsNone();
        Skin->SetThemeRole(Value.bLocked ? EWUIBrush::SlotDisabled : bSocket ? EWUIBrush::Socket : EWUIBrush::Slot);
    }
    if (ItemName) ItemName->SetVisibility(!bOccupied || !Value.Icon.IsNull() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (TagLabel)
		TagLabel->SetText(WEnhancementPresentation::Query(Value.TargetQuery));
	if (EffectStateLabel)
		EffectStateLabel->SetText(WEnhancementPresentation::State(Value.EffectState));
	// 보관 중·빈 소켓에는 미적용 표시를 붙이지 않는다. 판정은 도메인 사본만 읽는다.
	const bool bHasEffectState = bOccupied && !Value.bStorage && !Value.CircleId.IsNone() &&
		Value.EffectState != EWRuneEffectState::None && Value.EffectState != EWRuneEffectState::Stored;
	if (ActiveMark)
		ActiveMark->SetVisibility(bHasEffectState && Value.EffectState == EWRuneEffectState::Active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (InactiveMark)
		InactiveMark->SetVisibility(bHasEffectState && Value.EffectState != EWRuneEffectState::Active ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FText Tooltip = bOccupied ? FText::Format(WUITheme::Text(TEXT("Tooltip.Item")), Value.ItemName,
		Value.Description, WEnhancementPresentation::Modifiers(Value.Modifiers)) : FText::GetEmpty();
	if (bHasEffectState)
		Tooltip = FText::Format(WUITheme::Text(TEXT("Tooltip.RuneState")), Tooltip, WEnhancementPresentation::State(Value.EffectState));
	WUITheme::SetTooltip(this, Tooltip);
	OnSnapshotChanged(Snapshot);
}

void UWItemSlotWidget::SetCircleFocused(bool bFocused)
{
	if (CircleHighlight)
		CircleHighlight->SetVisibility(bFocused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UWItemSlotWidget::NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Super::NativeOnMouseEnter(Geometry, Event);
	OnCircleFocusChanged.Broadcast(this, true);
}

void UWItemSlotWidget::NativeOnMouseLeave(const FPointerEvent& Event)
{
	Super::NativeOnMouseLeave(Event);
	OnCircleFocusChanged.Broadcast(this, false);
}

void UWItemSlotWidget::NativeDestruct()
{
	OnCircleFocusChanged.Broadcast(this, false);
	Super::NativeDestruct();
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

void UWInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 반복 목록의 크기와 간격도 Designer가 제공한다.
	OnRuneMove.AddUObject(this, &ThisClass::RequestMove);
}

void UWInventoryWidget::ApplySnapshot(const FWInventoryView& Value)
{
    Snapshot = Value;
    if (ItemGrid)
    {
        ItemGrid->ClearChildren();
        int32 Index = 0;
        for (const auto& SlotValue : Value.Slots)
            if (SlotValue.bStorage || SlotValue.CircleId.IsNone())
                if (auto* Child = CreateItemSlot())
                {
                    Child->bInteractive = Value.bCanInteract;
                    Child->ApplySnapshot(SlotValue);
                    RegisterItemSlot(Child, SlotValue);
                    auto* GridSlot = ItemGrid->AddChildToUniformGrid(Child, Index / FMath::Max(1, InventoryColumns), Index % FMath::Max(1, InventoryColumns));
                    GridSlot->SetHorizontalAlignment(ItemHorizontalAlignment);
                    GridSlot->SetVerticalAlignment(ItemVerticalAlignment);
                    ++Index;
                }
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
		StatusText->SetText(Reason.IsEmpty() ? WRuneCraftingText(TEXT("Move.Accepted")) : Reason);
}

void UWItemSlotWidget::SetDropHighlight(bool bEligible)
{
    if (DropHighlight)
        DropHighlight->SetVisibility(bEligible && !Snapshot.bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (auto* Skin = Cast<UWThemeBorder>(Frame))
    {
        // 드래그 취소 뒤에도 소켓이 보관칸 모양으로 되돌아가지 않도록 같은 역할을 유지한다.
        const bool bSocket = !Snapshot.bStorage && !Snapshot.CircleId.IsNone();
        const EWUIBrush Idle = bSocket ? EWUIBrush::Socket : EWUIBrush::Slot;
        const EWUIBrush Focus = bSocket ? EWUIBrush::SocketFocus : EWUIBrush::SlotSelected;
        Skin->SetThemeRole(Snapshot.bLocked ? EWUIBrush::SlotDisabled : bEligible ? Focus : Idle);
    }
}
