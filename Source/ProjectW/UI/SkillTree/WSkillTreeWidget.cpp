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
	Canvas = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("NodesCanvas")));
}

void UWSkillTreeGraphWidget::ApplyNodes(const TArray<FWSkillTreeNodeView>& Nodes, EWSkillTreeBranch Branch)
{
	// 중첩 Designer 위젯은 플레이어 문맥 연결 전 초기화될 수 있어 실제 값 적용 때 다시 찾는다.
	Canvas = Cast<UCanvasPanel>(GetWidgetFromName(TEXT("NodesCanvas")));
	if (!Canvas || !NodeCardClass)
	{
		UE_LOG(LogTemp, Error, TEXT("SkillTree graph display missing Canvas=%d NodeCardClass=%s"), Canvas != nullptr, *GetNameSafe(NodeCardClass.Get()));
		return;
	}
	VisibleNodes.Empty();
	Canvas->ClearChildren();
	for (const auto& Node : Nodes)
	{
		if (Node.Branch != Branch)
			continue;
		VisibleNodes.Add(Node);
		auto* Card = CreateWidget<UWSkillTreeNodeCard>(GetOwningPlayer(), NodeCardClass);
		Card->ApplySnapshot(Node);
		Card->OnDragStarted.AddWeakLambda(this, [this](UDragDropOperation* Op) { OnDragStarted.Broadcast(Op); });
		Card->OnSelected.AddWeakLambda(this, [this](FName Id) { OnNodeSelected.Broadcast(Id); });
		auto* CardSlot = Canvas->AddChildToCanvas(Card);
		CardSlot->SetPosition(Node.Position);
		CardSlot->SetSize(NodeSize);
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
			TArray<FVector2D> Points = { Parent->Position + FVector2D(NodeSize.X / 2, NodeSize.Y), Node.Position + FVector2D(NodeSize.X / 2, 0) };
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
	// Designer의 명명 연결점만 찾는다. 정적 문구·크기·배치는 저장된 WBP가 소유한다.
	CurrencyText = Cast<UTextBlock>(GetWidgetFromName(TEXT("CurrencyText")));
	StatusText = Cast<UTextBlock>(GetWidgetFromName(TEXT("StatusText")));
	DetailText = Cast<UTextBlock>(GetWidgetFromName(TEXT("DetailText")));
	Graph = Cast<UWSkillTreeGraphWidget>(GetWidgetFromName(TEXT("SkillGraph")));
	PurchaseButton = Cast<UWSkillTreeChoiceButton>(GetWidgetFromName(TEXT("PurchaseButton")));
	if (!CurrencyText || !StatusText || !DetailText || !Graph || !PurchaseButton)
	{
		UE_LOG(LogTemp, Error, TEXT("SkillTree Designer bindings missing"));
		return;
	}
	Graph->OnNodeSelected.AddUObject(this, &ThisClass::SelectNode);
	Graph->OnDragStarted.AddUObject(this, &ThisClass::BeginHighlight);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		auto* Tab = Cast<UWSkillTreeChoiceButton>(GetWidgetFromName(FName(*FString::Printf(TEXT("Branch%d"), Index))));
		if (!Tab)
			continue;
		Tab->InitializeChoice(FName(*FString::FromInt(Index)));
		Tab->OnChoice.AddUObject(this, &ThisClass::SelectBranch);
		BranchButtons.Add(Tab);
	}
	PurchaseButton->InitializeChoice(TEXT("Buy"));
	PurchaseButton->OnChoice.AddUObject(this, &ThisClass::HandleAction);
	if (auto* Close = Cast<UWSkillTreeChoiceButton>(GetWidgetFromName(TEXT("CloseButton"))))
	{
		Close->InitializeChoice(TEXT("Close"));
		Close->OnChoice.AddUObject(this, &ThisClass::HandleAction);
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
	if (!CurrencyText || !StatusText || !DetailText || !PurchaseButton)
		return;
	for (int32 Index = 0; Index < BranchButtons.Num(); ++Index)
		BranchButtons[Index]->SetBackgroundColor(Index == static_cast<int32>(SelectedBranch) ?
			FLinearColor(0.12f, 0.5f, 0.42f) : FLinearColor(0.06f, 0.22f, 0.21f));
	CurrencyText->SetText(FText::FromString(FString::Printf(TEXT("임무 보상 재화 %lld  ·  영구 진행"), Snapshot.Currency)));
	StatusText->SetText(Snapshot.Status);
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
