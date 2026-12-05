// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	const TCHAR* StateText(EWSkillNodeDisplayState State)
	{
		switch (State)
		{
		case EWSkillNodeDisplayState::Affordable: return TEXT("구매 가능");
		case EWSkillNodeDisplayState::Learned: return TEXT("습득");
		case EWSkillNodeDisplayState::InsufficientCurrency: return TEXT("재화 부족");
		default: return TEXT("잠김");
		}
	}

	UTextBlock* Text(UWidgetTree* Tree, const FString& Value, int32 Size)
	{
		auto* Label = Tree->ConstructWidget<UTextBlock>();
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.94f, 0.88f, 0.7f)));
		Label->SetText(FText::FromString(Value));
		Label->SetAutoWrapText(true);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}

	UWSkillTreeChoiceButton* Button(UWidgetTree* Tree, const FString& Label, FName Id)
	{
		auto* Result = Tree->ConstructWidget<UWSkillTreeChoiceButton>();
		Result->InitializeChoice(Id);
		Result->SetContent(Text(Tree, Label, 18));
		Result->SetBackgroundColor(FLinearColor(0.06f, 0.22f, 0.21f));
		return Result;
	}
}

void UWSkillTreeChoiceButton::InitializeChoice(FName Id)
{
	ChoiceId = Id;
	OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClick);
}

void UWSkillTreeChoiceButton::HandleClick()
{
	OnChoice.Broadcast(ChoiceId);
}

void UWSkillTreeGraphWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;
}

void UWSkillTreeGraphWidget::ApplyNodes(const TArray<FWSkillTreeNodeView>& Nodes, EWSkillTreeBranch Branch)
{
	VisibleNodes.Empty();
	Canvas->ClearChildren();
	for (const auto& Node : Nodes)
	{
		if (Node.Branch != Branch)
			continue;
		VisibleNodes.Add(Node);
		auto* Card = CreateWidget<UWSkillTreeNodeCard>(GetOwningPlayer());
		Card->ApplySnapshot(Node);
		Card->OnSelected.AddWeakLambda(this, [this](FName Id) { OnNodeSelected.Broadcast(Id); });
		auto* CardSlot = Canvas->AddChildToCanvas(Card);
		CardSlot->SetPosition(Node.Position);
		CardSlot->SetSize(FVector2D(220, 96));
	}
	if (VisibleNodes.IsEmpty())
	{
		auto* Empty = Text(WidgetTree, TEXT("이 계열의 술법과 수련은 준비 중입니다."), 20);
		auto* EmptySlot = Canvas->AddChildToCanvas(Empty);
		EmptySlot->SetPosition(FVector2D(30, 30));
		EmptySlot->SetSize(FVector2D(600, 80));
	}
}

int32 UWSkillTreeGraphWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	// 연결은 같은 계열의 안정 ID로만 찾는다. 다른 계열 선행 조건은 상세 문구에 표시한다.
	for (const auto& Node : VisibleNodes)
	{
		for (FName Required : Node.Prerequisites)
		{
			const auto* Parent = VisibleNodes.FindByPredicate([Required](const auto& Item) { return Item.NodeId == Required; });
			if (!Parent)
				continue;
			TArray<FVector2D> Points = { Parent->Position + FVector2D(110, 96), Node.Position + FVector2D(110, 0) };
			const FLinearColor Color = Parent->State == EWSkillNodeDisplayState::Learned ?
				FLinearColor(0.85f, 0.65f, 0.25f) : FLinearColor(0.25f, 0.32f, 0.3f);
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points,
				ESlateDrawEffect::None, Color, true, 3);
		}
	}
	return Super::NativePaint(Args, Geometry, Culling, Elements, Layer + 1, Style, bEnabled);
}

void UWSkillTreeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (WidgetTree->RootWidget)
		return;
	// 테스트용 임시 UI: 소방군의 청록·크림·황토색 비도트 화면이다. 정식 프레임·콘텐츠로 교체한다.
	auto* Root = WidgetTree->ConstructWidget<UBorder>();
	Root->SetBrushColor(FLinearColor(0.008f, 0.02f, 0.02f, 0.96f));
	WidgetTree->RootWidget = Root;
	auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Root->SetContent(Scale);
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1120);
	Size->SetHeightOverride(740);
	Scale->SetContent(Size);
	auto* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(FLinearColor(0.015f, 0.055f, 0.05f, 0.98f));
	Panel->SetPadding(FMargin(24));
	Size->SetContent(Panel);
	auto* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Lines);
	Lines->AddChildToVerticalBox(Text(WidgetTree, TEXT("소방군 · 술법과 수련"), 28));
	CurrencyText = Text(WidgetTree, TEXT(""), 20);
	Lines->AddChildToVerticalBox(CurrencyText)->SetPadding(FMargin(0, 8));
	auto* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	Lines->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0, 6));
	const TCHAR* Names[] = { TEXT("화재진압"), TEXT("인명구조"), TEXT("근접전투"), TEXT("병법") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		auto* Tab = Button(WidgetTree, Names[Index], FName(*FString::FromInt(Index)));
		Tab->OnChoice.AddUObject(this, &ThisClass::SelectBranch);
		BranchButtons.Add(Tab);
		Tabs->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(0, 0, 12, 0));
	}
	auto* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Lines->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* GraphSize = WidgetTree->ConstructWidget<USizeBox>();
	GraphSize->SetWidthOverride(740);
	GraphSize->SetHeightOverride(360);
	Graph = CreateWidget<UWSkillTreeGraphWidget>(GetOwningPlayer());
	Graph->OnNodeSelected.AddUObject(this, &ThisClass::SelectNode);
	GraphSize->SetContent(Graph);
	Body->AddChildToHorizontalBox(GraphSize);
	DetailText = Text(WidgetTree, TEXT("노드를 선택하면 효과와 선행 조건을 확인합니다."), 18);
	Body->AddChildToHorizontalBox(DetailText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	StatusText = Text(WidgetTree, TEXT(""), 16);
	Lines->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0, 8));
	auto* Slots = WidgetTree->ConstructWidget<UHorizontalBox>();
	Lines->AddChildToVerticalBox(Slots)->SetPadding(FMargin(0, 0, 0, 10));
	for (EWAbilitySlot SlotId : { EWAbilitySlot::BasicAttack, EWAbilitySlot::SpecialAttack })
	{
		auto* EquipSlot = CreateWidget<UWSkillTreeEquipSlot>(GetOwningPlayer());
		FWSkillTreeSlotView InitialSlot;
		InitialSlot.Slot = SlotId;
		InitialSlot.Label = FText::FromString(SlotId == EWAbilitySlot::BasicAttack ? TEXT("기본공격 [좌클릭]") : TEXT("특수공격 [우클릭]"));
		InitialSlot.AbilityName = FText::FromString(TEXT("연결 대기"));
		EquipSlot->ApplySnapshot(InitialSlot);
		EquipSlot->OnEquipRequested.AddUObject(this, &ThisClass::RequestEquip);
		auto* SlotSize = WidgetTree->ConstructWidget<USizeBox>();
		SlotSize->SetHeightOverride(72);
		SlotSize->SetContent(EquipSlot);
		auto* Layout = Slots->AddChildToHorizontalBox(SlotSize);
		Layout->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Layout->SetPadding(FMargin(0, 0, 12, 0));
		EquipSlots.Add(EquipSlot);
	}
	auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	Lines->AddChildToVerticalBox(Actions);
	PurchaseButton = Button(WidgetTree, TEXT("배우기 / 강화"), TEXT("Buy"));
	auto* Close = Button(WidgetTree, TEXT("닫기"), TEXT("Close"));
	for (auto* Action : { PurchaseButton.Get(), Close })
	{
		Action->OnChoice.AddUObject(this, &ThisClass::HandleAction);
		Actions->AddChildToHorizontalBox(Action)->SetPadding(FMargin(0, 0, 16, 0));
	}
}

void UWSkillTreeWidget::ApplySnapshot(const FWSkillTreeView& Value)
{
	Snapshot = Value;
	if (Graph)
		Graph->ApplyNodes(Snapshot.Nodes, SelectedBranch);
	RefreshDisplay();
	OnSnapshotChanged(Snapshot);
}

void UWSkillTreeWidget::SelectBranch(FName BranchId)
{
	SelectedBranch = static_cast<EWSkillTreeBranch>(FCString::Atoi(*BranchId.ToString()));
	SelectedNode = NAME_None;
	if (Graph)
		Graph->ApplyNodes(Snapshot.Nodes, SelectedBranch);
	RefreshDisplay();
}

void UWSkillTreeWidget::SelectNode(FName NodeId)
{
	SelectedNode = NodeId;
	RefreshDisplay();
}

void UWSkillTreeWidget::RefreshDisplay()
{
	if (!CurrencyText)
		return;
	for (int32 Index = 0; Index < BranchButtons.Num(); ++Index)
		BranchButtons[Index]->SetBackgroundColor(Index == static_cast<int32>(SelectedBranch) ?
			FLinearColor(0.12f, 0.5f, 0.42f) : FLinearColor(0.06f, 0.22f, 0.21f));
	CurrencyText->SetText(FText::FromString(FString::Printf(TEXT("임무 보상 재화 %lld  ·  영구 진행"), Snapshot.Currency)));
	StatusText->SetText(Snapshot.Status);
	for (int32 Index = 0; Index < EquipSlots.Num() && Index < Snapshot.Slots.Num(); ++Index)
	{
		EquipSlots[Index]->ApplySnapshot(Snapshot.Slots[Index]);
		EquipSlots[Index]->SetIsEnabled(Snapshot.bReady);
	}
	const auto* Node = Snapshot.Nodes.FindByPredicate([this](const auto& Item) { return Item.NodeId == SelectedNode; });
	PurchaseButton->SetIsEnabled(Snapshot.bReady && Node && Node->State == EWSkillNodeDisplayState::Affordable);
	if (!Node)
	{
		DetailText->SetText(FText::FromString(TEXT("노드를 선택하면 효과와 선행 조건을 확인합니다.")));
		return;
	}
	FString Requirements;
	for (FName Id : Node->Prerequisites)
	{
		const auto* Parent = Snapshot.Nodes.FindByPredicate([Id](const auto& Item) { return Item.NodeId == Id; });
		Requirements += (Requirements.IsEmpty() ? TEXT("") : TEXT("\n")) + (Parent ? Parent->DisplayName.ToString() : Id.ToString());
	}
	DetailText->SetText(FText::FromString(FString::Printf(TEXT("%s\n\n%s\n\n선행 조건\n%s\n\n%s%s"),
		*Node->DisplayName.ToString(), *Node->Description.ToString(), Requirements.IsEmpty() ? TEXT("없음") : *Requirements,
		StateText(Node->State), Node->bDevelopmentSample ? TEXT("\n\n검증용 샘플 · 최종 밸런스 미정") : TEXT(""))));
}

void UWSkillTreeWidget::HandleAction(FName Action)
{
	if (Action == TEXT("Buy"))
		RequestPurchase(SelectedNode);
	else
		RequestClose();
}

void UWSkillTreeWidget::RequestPurchase(FName NodeId)
{
	OnPurchaseRequested.Broadcast(NodeId);
}

void UWSkillTreeWidget::RequestEquip(const FWLearnedSkillDrag& Request, EWAbilitySlot TargetSlot)
{
	OnEquipRequested.Broadcast(Request, TargetSlot);
}

FReply UWSkillTreeWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::K)
	{
		RequestClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}
