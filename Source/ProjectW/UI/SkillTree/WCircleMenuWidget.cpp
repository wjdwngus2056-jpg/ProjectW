// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCircleMenuWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "WSkillTreeDragWidgets.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"

void UWCircleSkillSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 술법 이름과 태그도 저장된 Designer 항목의 연결점에만 전달한다.
}

void UWCircleSkillSlotWidget::Apply(const FWCircleSkillView& Value, bool bEditable)
{
	Snapshot = Value;
	bInteractive = bEditable;
	if (Label)
		Label->SetText(Value.Name.IsEmpty() ? WUITheme::Text(TEXT("Spell.EmptySlot")) : FText::FromString(Value.Name.ToString().Left(2)));
	if (TagLabel)
		TagLabel->SetText(Value.TagText);
	if (SkillIcon)
    {
        auto* Icon = Value.Icon.LoadSynchronous();
        SkillIcon->SetBrushFromTexture(Icon);
        SkillIcon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (Label) Label->SetVisibility(Icon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
	if (EnhancementFrame)
		EnhancementFrame->SetThemeRole(Value.EnhancementStage >= 2 ? EWUIBrush::SpellRoundTier2 :
			Value.EnhancementStage == 1 ? EWUIBrush::SpellRoundTier1 : EWUIBrush::SpellRoundBase);
	WUITheme::SetTooltip(this, Value.Tooltip);
}

FReply UWCircleSkillSlotWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bInteractive && Snapshot.bAvailable && !Snapshot.Drag.NodeId.IsNone())
		return UWidgetBlueprintLibrary::DetectDragIfPressed(Event, this, EKeys::LeftMouseButton).NativeReply;
	return FReply::Handled();
}

void UWCircleSkillSlotWidget::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation)
{
	if (!bInteractive || !Snapshot.bAvailable || Snapshot.Drag.NodeId.IsNone())
		return;
	auto* Drag = NewObject<UWSkillDragOperation>(this);
	Drag->Request = Snapshot.Drag;
	Drag->EligibleTargets = Snapshot.EligibleTargets;
	auto* Visual = CreateWidget<UWCircleSkillSlotWidget>(GetOwningPlayer(), GetClass());
	Visual->Apply(Snapshot, false);
	Visual->SetVisibility(ESlateVisibility::HitTestInvisible);
	Drag->DefaultDragVisual = Visual;
	Drag->Pivot = EDragPivot::CenterCenter;
	Operation = Drag;
	OnDragStarted.Broadcast(Drag);
}

bool UWCircleSkillSlotWidget::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	const auto* Drag = Cast<UWSkillDragOperation>(Operation);
	if (!bInteractive || !Drag || !Drag->EligibleTargets.Contains(Snapshot.TargetId))
		return false;
	OnPlaceRequested.Broadcast(Drag->Request, Snapshot.TargetId, Snapshot.bHotbar);
	return true;
}

void UWHotbarKeySelector::InitializeKey(FName TargetSlot, FKey Key)
{
	SlotId = TargetSlot;
	SetAllowModifierKeys(false);
	SetAllowGamepadKeys(false);
	SetSelectedKey(FInputChord(Key));
	OnKeySelected.AddUniqueDynamic(this, &ThisClass::HandleKey);
}

void UWHotbarKeySelector::HandleKey(FInputChord Chord)
{
	OnRequested.Broadcast(SlotId, Chord.Key);
}

void UWCircleMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    // 모든 화면 계층은 Designer에 저장한다. 없으면 임시 화면을 재생성하지 않는다.
    CirclePanel = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("CirclePanel")));
    RightPanel = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("RightPanel")));
    Header = Cast<UTextBlock>(GetWidgetFromName(TEXT("Header")));
    if (auto* Button = Cast<UButton>(GetWidgetFromName(TEXT("CloseButton"))))
        Button->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestClose);
}

void UWCircleMenuWidget::SetHeader(const FString& Title)
{
	if (Header)
		Header->SetText(FText::FromString(Title));
}

void UWCircleMenuWidget::RegisterTarget(FName Id, UWidget* Widget, const FText& Text)
{
	Targets.Add(Id, { Widget, Text });
}

void UWCircleMenuWidget::RegisterItemSlot(UWItemSlotWidget* Widget, const FWItemSlotView& Value)
{
	RegisterTarget(Value.SlotId, Widget, FText::FromString(Value.Label.ToString() + TEXT("\n") +
		(Value.bLocked ? TEXT("잠김") : Value.Drag.ItemId.IsValid() ? Value.ItemName.ToString() : TEXT("비어 있음"))));
	Widget->OnDragStarted.RemoveAll(this);
	Widget->OnDragStarted.AddUObject(this, &ThisClass::BeginHighlight);
	Widget->OnMoveRequested.AddUniqueDynamic(this, &ThisClass::ForwardMove);
}

void UWCircleMenuWidget::ForwardMove(const FWItemMoveRequest& Request)
{
	OnRuneMove.Broadcast(Request);
}

UWItemSlotWidget* UWCircleMenuWidget::CreateItemSlot(bool bSocket)
{
	// 누락된 표시 에셋을 네이티브 임시 항목으로 대체하지 않는다.
	const auto Class = bSocket ? RuneSocketClass : ItemSlotClass;
	return Class ? CreateWidget<UWItemSlotWidget>(GetOwningPlayer(), Class) : nullptr;
}

void UWCircleMenuWidget::ApplyLoadout(const FWCircleLoadoutView& Value, bool bSkillMode)
{
	if (!CircleFocus)
		CircleFocus = NewObject<UWCircleFocusPresenter>(this);
	CircleFocus->Initialize(this, CircleFocusWidgets);
    EndHighlight(ActiveDrag);
    Targets.Empty();
    ApplyDesignerCircles(Value, bSkillMode);
	CircleFocus->SetSelectedCircle(NAME_None);
}

void UWCircleMenuWidget::BeginHighlight(UDragDropOperation* Operation)
{
    EndHighlight(ActiveDrag);
    if (!Operation) return;
    ActiveDrag = Operation;
    Operation->OnDrop.AddUniqueDynamic(this, &ThisClass::EndHighlight);
    Operation->OnDragCancelled.AddUniqueDynamic(this, &ThisClass::EndHighlight);
    const auto* Skill = Cast<UWSkillDragOperation>(Operation);
    const auto* Item = Cast<UWItemDragOperation>(Operation);
    const TArray<FName> Eligible = Skill ? Skill->EligibleTargets : Item ? Item->EligibleTargets : TArray<FName>();
    // 강조도 기존 항목의 테마 역할만 바꾸며 허용 판정은 도메인의 값에 맡긴다.
    for (const auto& Target : Targets)
        if (Target.Value.Widget.IsValid())
        {
            if (auto* TargetWidget = Cast<UWItemSlotWidget>(Target.Value.Widget.Get())) TargetWidget->SetDropHighlight(Eligible.Contains(Target.Key));
            if (auto* TargetWidget = Cast<UWCircleSkillSlotWidget>(Target.Value.Widget.Get())) TargetWidget->SetDropHighlight(Eligible.Contains(Target.Key));
        }
}

void UWCircleMenuWidget::EndHighlight(UDragDropOperation* Operation)
{
    if (ActiveDrag) { ActiveDrag->OnDrop.RemoveAll(this); ActiveDrag->OnDragCancelled.RemoveAll(this); }
    ActiveDrag = nullptr;
    for (const auto& Target : Targets)
        if (Target.Value.Widget.IsValid())
        {
            if (auto* TargetWidget = Cast<UWItemSlotWidget>(Target.Value.Widget.Get())) TargetWidget->SetDropHighlight(false);
            if (auto* TargetWidget = Cast<UWCircleSkillSlotWidget>(Target.Value.Widget.Get())) TargetWidget->SetDropHighlight(false);
        }
}

void UWCircleMenuWidget::NativeDestruct()
{
	if (CircleFocus)
		CircleFocus->Reset();
	EndHighlight(ActiveDrag);
	Targets.Empty();
	Super::NativeDestruct();
}

void UWCircleMenuWidget::ApplyDesignerCircles(const FWCircleLoadoutView& Value, bool bSkillMode)
{
	auto WidgetId = [](const TCHAR* Prefix, FName Id)
	{
		return FName(*(FString(Prefix) + Id.ToString().Replace(TEXT("."), TEXT("_"))));
	};
	for (const auto& Circle : Value.Inventory.Circles)
	{
		const auto* Skill = Value.Skills.FindByPredicate([&Circle](const auto& S) { return S.CircleId == Circle.CircleId; });
		auto* SkillWidget = Cast<UWCircleSkillSlotWidget>(GetWidgetFromName(WidgetId(TEXT("Skill_"), Circle.CircleId)));
		if (Skill && SkillWidget)
		{
			SkillWidget->Apply(*Skill, false);
			CircleFocus->RegisterWidget(SkillWidget, Circle.CircleId);
			RegisterTarget(Skill->TargetId, SkillWidget, Skill->Label);
		}
		for (const auto& SlotValue : Value.Inventory.Slots)
		{
			if (SlotValue.bStorage || SlotValue.CircleId != Circle.CircleId)
				continue;
			auto* Widget = Cast<UWItemSlotWidget>(GetWidgetFromName(WidgetId(TEXT("Socket_"), SlotValue.SlotId)));
			if (!Widget)
				continue;
			// 위치·크기·표현은 저장된 Designer가 소유하고 C++은 기존 드래그 값/요청만 연결한다.
			Widget->bInteractive = !bSkillMode && Value.Inventory.bCanInteract;
			Widget->ApplySnapshot(SlotValue);
			CircleFocus->RegisterWidget(Widget, Circle.CircleId);
			RegisterItemSlot(Widget, SlotValue);

		}
	}
}

void UWCircleSkillSlotWidget::SetDropHighlight(bool bEligible)
{
    if (DropHighlight)
        DropHighlight->SetVisibility(bEligible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (auto* Skin = Cast<UWThemeBorder>(Frame))
        Skin->SetThemeRole(bEligible ? EWUIBrush::SlotSelected : EWUIBrush::Slot);
}

void UWCircleSkillSlotWidget::SetCircleFocused(bool bFocused)
{
	if (CircleHighlight)
		CircleHighlight->SetVisibility(bFocused ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UWCircleSkillSlotWidget::NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Super::NativeOnMouseEnter(Geometry, Event);
	OnCircleFocusChanged.Broadcast(this, true);
}

void UWCircleSkillSlotWidget::NativeOnMouseLeave(const FPointerEvent& Event)
{
	Super::NativeOnMouseLeave(Event);
	OnCircleFocusChanged.Broadcast(this, false);
}

void UWCircleSkillSlotWidget::NativeDestruct()
{
	OnCircleFocusChanged.Broadcast(this, false);
	Super::NativeDestruct();
}
