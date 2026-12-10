// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCircleMenuWidget.h"
#include "WSkillTreeDragWidgets.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"
#include "ProjectW/UI/Inventory/WRuneLinkWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Styling/CoreStyle.h"

namespace
{
	UTextBlock* Label(UWidgetTree* Tree, const FString& Text, int32 Size = 16)
	{
		auto* Value = Tree->ConstructWidget<UTextBlock>();
		Value->SetText(FText::FromString(Text));
		Value->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Value->SetAutoWrapText(true);
		Value->SetColorAndOpacity(FLinearColor(0.93f, 0.87f, 0.72f));
		Value->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Value;
	}

	void Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size, int32 Z = 0)
	{
		auto* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		Slot->SetZOrder(Z);
	}
}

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
		Label->SetText(Value.Label);
	if (TagLabel)
		TagLabel->SetText(Value.TagText);
	if (Frame)
		Frame->SetBrushColor(Value.bAvailable ? FLinearColor(0.08f, 0.29f, 0.26f) : FLinearColor(0.10f, 0.13f, 0.14f));
	SetToolTipText(Value.Tooltip);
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
	Visual->SetDesiredSizeInViewport({150, 76});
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
	SetKeySelectionText(FText::FromString(TEXT("키 입력…")));
	OnKeySelected.AddUniqueDynamic(this, &ThisClass::HandleKey);
}

void UWHotbarKeySelector::HandleKey(FInputChord Chord)
{
	OnRequested.Broadcast(SlotId, Chord.Key);
}

void UWCircleMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree->RootWidget)
	{
		// 기존 I/K 공용 도메인을 유지하며 Designer가 배치한 컨테이너에만 값을 채운다.
		Layout = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("Layout")));
		CirclePanel = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("CirclePanel")));
		BarPanel = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("BarPanel")));
		RightPanel = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("RightPanel")));
		Highlight = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("Highlight")));
		Header = Cast<UTextBlock>(GetWidgetFromName(TEXT("Header")));
		return;
	}
	// 동일한 공통 틀을 두 등록 화면이 상속한다. 정식 조선풍 아트로 교체할 테스트용 임시 UI다.
	auto* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(FLinearColor(0.008f, 0.02f, 0.025f, 0.98f));
	WidgetTree->RootWidget = Shade;
	auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Shade->SetContent(Scale);
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1420);
	Size->SetHeightOverride(840);
	Scale->SetContent(Size);
	Layout = WidgetTree->ConstructWidget<UCanvasPanel>();
	Size->SetContent(Layout);
	Header = Label(WidgetTree, TEXT("소방군 · 서클 장착"), 26);
	Place(Layout, Header, {26, 18}, {1300, 44});
	Place(Layout, Label(WidgetTree, TEXT("서클은 강화를 구성하고, 단축바는 장착한 술법을 사용합니다.")), {26, 65}, {1300, 30});
	CirclePanel = WidgetTree->ConstructWidget<UCanvasPanel>();
	Place(Layout, CirclePanel, {16, 106}, {550, 530});
	RightPanel = WidgetTree->ConstructWidget<UCanvasPanel>();
	Place(Layout, RightPanel, {590, 108}, {800, 570});
	BarPanel = WidgetTree->ConstructWidget<UCanvasPanel>();
	Place(Layout, BarPanel, {26, 680}, {1360, 126});
	Place(Layout, Label(WidgetTree, TEXT("테스트용 임시 UI · 서클/소켓/단축바 수와 지급 술법은 검증용 구성 · [I/K] 또는 [Esc] 닫기"), 14), {26, 812}, {1360, 26});
	Highlight = WidgetTree->ConstructWidget<UCanvasPanel>();
	Place(Layout, Highlight, {0, 0}, {1420, 840}, 10000);
	Highlight->SetVisibility(ESlateVisibility::HitTestInvisible);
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

void UWCircleMenuWidget::AddRuneLink(FVector2D SkillCenter, FVector2D SocketCenter, bool bActive)
{
	if (!RuneLinkClass || !CirclePanel)
		return;
	if (auto* DesignerLinks = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("RuneLinkCanvas"))))
	{
		// 연결선의 양 끝은 Designer에 저장된 실제 슬롯 중심을 따른다.
		const FVector2D Delta = SocketCenter - SkillCenter;
		if (Delta.Size() < 1)
			return;
		auto* Line = CreateWidget<UWRuneLinkWidget>(GetOwningPlayer(), RuneLinkClass);
		Line->ApplyState(bActive);
		const FVector2D Size(Delta.Size(), 16);
		Place(DesignerLinks, Line, (SkillCenter + SocketCenter) * 0.5 - Size * 0.5, Size);
		Line->SetRenderTransformPivot({0.5, 0.5});
		Line->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
		return;
	}
	TArray<FVector2D> Points;
	const double Offset = SocketCenter.X - SkillCenter.X;
	// 다른 써클의 술법 카드를 관통해 잘못 연결된 것처럼 보이지 않도록 카드 옆으로 우회한다.
	if (FMath::Abs(Offset) > 90)
	{
		Points = { SkillCenter + FVector2D(Offset > 0 ? 90 : -90, 0),
			FVector2D(SocketCenter.X, SkillCenter.Y), SocketCenter - FVector2D(0, 36) };
	}
	else
	{
		// 아래쪽 소켓은 다른 소켓의 몸체도 가로지르지 않도록 공통 패널의 오른쪽 여백을 사용한다.
		Points = { SkillCenter + FVector2D(90, 0), FVector2D(540, SkillCenter.Y),
			FVector2D(540, SocketCenter.Y), SocketCenter + FVector2D(53, 0) };
	}
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		const FVector2D Delta = Points[Index] - Points[Index - 1];
		if (Delta.Size() < 1)
			continue;
		auto* Line = CreateWidget<UWRuneLinkWidget>(GetOwningPlayer(), RuneLinkClass);
		Line->ApplyState(bActive);
		const FVector2D Size(Delta.Size(), 16);
		Place(CirclePanel, Line, (Points[Index] + Points[Index - 1]) * 0.5 - Size * 0.5, Size, -1);
		Line->SetRenderTransformPivot({0.5, 0.5});
		Line->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
	}
}

void UWCircleMenuWidget::ApplyLoadout(const FWCircleLoadoutView& Value, bool bSkillMode)
{
	EndHighlight(ActiveDrag);
	if (!CirclePanel || !BarPanel)
		return;
	Targets.Empty();
	BarPanel->ClearChildren();
	if (GetWidgetFromName(TEXT("RuneLinkCanvas")))
		ApplyDesignerCircles(Value, bSkillMode);
	else
	{
		CirclePanel->ClearChildren();
		auto* Diagram = CreateWidget<UWCircleDiagram>(GetOwningPlayer());
		Diagram->CircleCount = Value.Inventory.Circles.Num();
		Diagram->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(CirclePanel, Diagram, {0, 0}, {520, 520});
		auto* Heart = Label(WidgetTree, TEXT("심장"), 25);
		Heart->SetColorAndOpacity(FLinearColor(0.95f, 0.36f, 0.32f));
		Place(CirclePanel, Heart, {237, 240}, {80, 40});
		for (int32 Index = 0; Index < Value.Inventory.Circles.Num(); ++Index)
		{
			const auto& Circle = Value.Inventory.Circles[Index];
			const auto* Skill = Value.Skills.FindByPredicate([&Circle](const auto& S) { return S.CircleId == Circle.CircleId; });
			const float Radius = Value.Inventory.Circles.Num() == 1 ? 120 : 120 + Index * 90.0f / FMath::Max(1, Value.Inventory.Circles.Num() - 1);
			if (Skill && CircleSkillSlotClass)
			{
				auto* Widget = CreateWidget<UWCircleSkillSlotWidget>(GetOwningPlayer(), CircleSkillSlotClass);
				Widget->Apply(*Skill, bSkillMode && Circle.bUnlocked);
				Widget->OnPlaceRequested.AddWeakLambda(this, [this](const auto& R, FName T, bool B) { OnPlaceRequested.Broadcast(R, T, B); });
				Widget->OnDragStarted.AddUObject(this, &ThisClass::BeginHighlight);
				Place(CirclePanel, Widget, {170, 260 - Radius - 40}, {180, 80});
				RegisterTarget(Skill->TargetId, Widget, Skill->Label);
			}
			const auto Sockets = Value.Inventory.Slots.FilterByPredicate([&Circle](const auto& S) { return S.CircleId == Circle.CircleId && !S.bStorage; });
			for (int32 Socket = 0; Socket < Sockets.Num(); ++Socket)
			{
				const float Angle = -PI / 2 + 2 * PI * (Socket + 1) / (Sockets.Num() + 1);
				const FVector2D Center(260 + FMath::Cos(Angle) * Radius, 260 + FMath::Sin(Angle) * Radius);
				if (Skill && Skill->bAvailable && Sockets[Socket].Drag.ItemId.IsValid())
					AddRuneLink({260, 260 - Radius}, Center, Sockets[Socket].EffectState == EWRuneEffectState::Active &&
						Sockets[Socket].LinkedAbilityId == Skill->AbilityId);
				auto* Widget = CreateItemSlot(true);
				if (!Widget)
					continue;
				Widget->bInteractive = !bSkillMode && Value.Inventory.bCanInteract;
				Widget->ApplySnapshot(Sockets[Socket]);
				Place(CirclePanel, Widget, Center - FVector2D(53, 36), {106, 72});
				RegisterItemSlot(Widget, Sockets[Socket]);
			}
		}
	}
	Place(BarPanel, Label(WidgetTree, TEXT("단축바 · 장착한 술법을 끌어 배정 / 키 버튼을 눌러 변경"), 17), {0, 0}, {1200, 28});
	// Designer의 단축바 패널 폭을 나누어 다섯 번째 항목도 화면 안에 배치한다.
	const auto* BarLayout = Cast<UCanvasPanelSlot>(BarPanel->Slot);
	const float BarWidth = BarLayout ? FMath::Max(1.0, BarLayout->GetSize().X) : 1360.0;
	const float EntryWidth = BarWidth / FMath::Max(1, Value.Hotbar.Num());
	const float KeyWidth = FMath::Min(96.0f, EntryWidth * 0.3f);
	const float SkillWidth = FMath::Max(1.0f, EntryWidth - KeyWidth - 14.0f);
	for (int32 Index = 0; Index < Value.Hotbar.Num(); ++Index)
	{
		if (!CircleSkillSlotClass)
			continue;
		const auto& BarSlot = Value.Hotbar[Index];
		auto* Widget = CreateWidget<UWCircleSkillSlotWidget>(GetOwningPlayer(), CircleSkillSlotClass);
		Widget->Apply(BarSlot, bSkillMode);
		Widget->OnPlaceRequested.AddWeakLambda(this, [this](const auto& R, FName T, bool B) { OnPlaceRequested.Broadcast(R, T, B); });
		Widget->OnDragStarted.AddUObject(this, &ThisClass::BeginHighlight);
		Place(BarPanel, Widget, {Index * EntryWidth, 32}, {SkillWidth, 76});
		RegisterTarget(BarSlot.TargetId, Widget, BarSlot.Label);
		auto* Selector = WidgetTree->ConstructWidget<UWHotbarKeySelector>();
		Selector->InitializeKey(BarSlot.TargetId, BarSlot.Key);
		Selector->OnRequested.AddWeakLambda(this, [this](FName Id, FKey Key) { OnKeyRequested.Broadcast(Id, Key); });
		Selector->SetIsEnabled(bSkillMode && BarSlot.Key.IsValid());
		Place(BarPanel, Selector, {Index * EntryWidth + SkillWidth + 4, 32}, {KeyWidth, 76});
	}
}

void UWCircleMenuWidget::BeginHighlight(UDragDropOperation* Operation)
{
	EndHighlight(ActiveDrag);
	if (!Operation || !Highlight || !Layout)
		return;
	ActiveDrag = Operation;
	Operation->OnDrop.AddUniqueDynamic(this, &ThisClass::EndHighlight);
	Operation->OnDragCancelled.AddUniqueDynamic(this, &ThisClass::EndHighlight);
	const auto* Skill = Cast<UWSkillDragOperation>(Operation);
	const auto* Item = Cast<UWItemDragOperation>(Operation);
	const TArray<FName> Eligible = Skill ? Skill->EligibleTargets : Item ? Item->EligibleTargets : TArray<FName>();
	auto* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrushColor(FLinearColor(0, 0, 0, 0.78f));
	Place(Highlight, Shade, {0, 0}, {1420, 840});
	// 표시 사본만 어둠막 위에 그린다. 히트 테스트는 원래 슬롯에 전달되어 실제 요청 경로가 유지된다.
	for (FName Id : Eligible)
	{
		const auto* Target = Targets.Find(Id);
		if (!Target || !Target->Widget.IsValid())
			continue;
		const auto& Geometry = Target->Widget->GetCachedGeometry();
		const auto& Root = Layout->GetCachedGeometry();
		const FVector2D Position = Root.AbsoluteToLocal(Geometry.LocalToAbsolute(FVector2D::ZeroVector));
		const FVector2D Extent = Root.AbsoluteToLocal(Geometry.LocalToAbsolute(Geometry.GetLocalSize())) - Position;
		auto* Glow = WidgetTree->ConstructWidget<UBorder>();
		Glow->SetBrushColor(FLinearColor(0.38f, 1, 0.72f));
		Glow->SetPadding(FMargin(3));
		auto* Inner = WidgetTree->ConstructWidget<UBorder>();
		Inner->SetBrushColor(FLinearColor(0.035f, 0.25f, 0.20f));
		auto* Text = Label(WidgetTree, Target->Label.ToString(), 15);
		Text->SetJustification(ETextJustify::Center);
		Inner->SetContent(Text);
		Glow->SetContent(Inner);
		Place(Highlight, Glow, Position - FVector2D(3), Extent + FVector2D(6), 1);
	}
}

void UWCircleMenuWidget::EndHighlight(UDragDropOperation* Operation)
{
	if (ActiveDrag)
	{
		ActiveDrag->OnDrop.RemoveAll(this);
		ActiveDrag->OnDragCancelled.RemoveAll(this);
	}
	ActiveDrag = nullptr;
	if (Highlight)
		Highlight->ClearChildren();
}

void UWCircleMenuWidget::NativeDestruct()
{
	EndHighlight(ActiveDrag);
	Targets.Empty();
	Super::NativeDestruct();
}

void UWCircleMenuWidget::ApplyDesignerCircles(const FWCircleLoadoutView& Value, bool bSkillMode)
{
	if (auto* Links = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("RuneLinkCanvas"))))
		Links->ClearChildren();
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
			RegisterItemSlot(Widget, SlotValue);
			const auto* SkillPosition = SkillWidget ? Cast<UCanvasPanelSlot>(SkillWidget->Slot) : nullptr;
			const auto* SocketPosition = Cast<UCanvasPanelSlot>(Widget->Slot);
			if (Skill && Skill->bAvailable && SlotValue.Drag.ItemId.IsValid() && SkillPosition && SocketPosition)
				AddRuneLink(SkillPosition->GetPosition() + SkillPosition->GetSize() * 0.5,
					SocketPosition->GetPosition() + SocketPosition->GetSize() * 0.5,
					SlotValue.EffectState == EWRuneEffectState::Active && SlotValue.LinkedAbilityId == Skill->AbilityId);
		}
	}
}
