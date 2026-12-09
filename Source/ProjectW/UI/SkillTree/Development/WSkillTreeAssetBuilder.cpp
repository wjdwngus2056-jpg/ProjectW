// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeAssetBuilder.h"

#if WITH_EDITOR
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ProjectW/UI/SkillTree/WSkillTreeWidget.h"
#include "Styling/CoreStyle.h"

namespace
{
	void Place(UCanvasPanel* Panel, UWidget* Child, FVector2D Position, FVector2D Size, int32 Z = 0)
	{
		auto* Slot = Panel->AddChildToCanvas(Child);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		Slot->SetZOrder(Z);
	}

	UTextBlock* Label(UWidgetTree* Tree, FName Name, const TCHAR* Text, int32 Size)
	{
		auto* Widget = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Widget->SetText(FText::FromString(Text));
		Widget->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Widget->SetColorAndOpacity(FLinearColor(0.94f, 0.88f, 0.7f));
		Widget->SetAutoWrapText(true);
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Widget;
	}

	UWSkillTreeChoiceButton* Button(UWidgetTree* Tree, FName Name, const TCHAR* Text)
	{
		auto* Widget = Tree->ConstructWidget<UWSkillTreeChoiceButton>(UWSkillTreeChoiceButton::StaticClass(), Name);
		Widget->SetContent(Label(Tree, FName(*(Name.ToString() + TEXT("Label"))), Text, 18));
		Widget->SetBackgroundColor(FLinearColor(0.06f, 0.22f, 0.21f));
		return Widget;
	}
}
#endif

bool UWSkillTreeAssetBuilder::BuildDesigner(UObject* Blueprint, FName Kind, TSubclassOf<UUserWidget> ChildTemplate)
{
#if WITH_EDITOR
	auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	if (!BP || !BP->WidgetTree || BP->WidgetTree->RootWidget)
		return false;
	BP->Modify();
	UWidgetTree* Tree = BP->WidgetTree.Get();
	Tree->Modify();
	if (Kind == TEXT("Card"))
	{
		auto* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NodeFrame"));
		Frame->SetPadding(FMargin(8));
		auto* Text = Label(Tree, TEXT("NodeLabel"), TEXT("술법 · 상태 · 비용"), 17);
		Text->SetJustification(ETextJustify::Center);
		Frame->SetContent(Text);
		Tree->RootWidget = Frame;
	}
	else if (Kind == TEXT("Graph"))
	{
		Tree->RootWidget = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NodesCanvas"));
	}
	else if (Kind == TEXT("Tree") && ChildTemplate && ChildTemplate->IsChildOf(UWSkillTreeGraphWidget::StaticClass()))
	{
		// 기존 I/K 공통 틀과 동일한 연결점이다. 실제 서클 상태·요청은 공용 부모가 처리한다.
		auto* Shade = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Shade"));
		Shade->SetBrushColor(FLinearColor(0.008f, 0.02f, 0.025f, 0.98f));
		Tree->RootWidget = Shade;
		auto* Scale = Tree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ScreenScale"));
		Shade->SetContent(Scale);
		auto* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ScreenSize"));
		Size->SetWidthOverride(1420);
		Size->SetHeightOverride(840);
		Scale->SetContent(Size);
		auto* Layout = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Layout"));
		Size->SetContent(Layout);
		Place(Layout, Label(Tree, TEXT("Header"), TEXT("소방군 · 술법과 수련 [K]"), 26), {26, 18}, {1300, 44});
		Place(Layout, Label(Tree, TEXT("LoadoutHelp"), TEXT("써클에 술법을 장착하고 단축바에 배정해 사용합니다."), 17), {26, 65}, {1300, 30});
		auto* Circles = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CirclePanel"));
		Place(Layout, Circles, {16, 106}, {550, 530});
		auto* Right = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RightPanel"));
		Place(Layout, Right, {590, 108}, {800, 570});
		auto* Bar = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BarPanel"));
		Place(Layout, Bar, {26, 680}, {1360, 126});
		auto* Highlight = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Highlight"));
		Place(Layout, Highlight, {0, 0}, {1420, 840}, 10000);
		Highlight->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Layout, Label(Tree, TEXT("PrototypeHelp"), TEXT("테스트용 임시 UI · 수치와 비용은 조정 가능한 초안 · [I/K] 또는 [Esc] 닫기"), 14), {26, 812}, {1360, 26});
		Place(Right, Label(Tree, TEXT("CurrencyText"), TEXT("임무 보상 재화 · 영구 진행"), 20), {0, 0}, {790, 38});
		const TCHAR* Names[] = { TEXT("멸화"), TEXT("구명"), TEXT("무예"), TEXT("병법") };
		for (int32 Index = 0; Index < 4; ++Index)
			Place(Right, Button(Tree, FName(*FString::Printf(TEXT("Branch%d"), Index)), Names[Index]), {Index * 112.0, 44}, {100, 38});
		auto* Graph = Tree->ConstructWidget<UWSkillTreeGraphWidget>(ChildTemplate.Get(), TEXT("SkillGraph"));
		Place(Right, Graph, {0, 98}, {470, 370});
		Place(Right, Label(Tree, TEXT("DetailText"), TEXT("노드를 선택하면 효과와 선행 조건을 확인합니다."), 17), {490, 98}, {300, 370});
		Place(Right, Label(Tree, TEXT("StatusText"), TEXT(""), 15), {0, 472}, {790, 52});
		Place(Right, Button(Tree, TEXT("PurchaseButton"), TEXT("배우기 / 강화")), {0, 532}, {190, 38});
		Place(Right, Button(Tree, TEXT("CloseButton"), TEXT("닫기")), {210, 532}, {100, 38});
	}
	else
		return false;
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	return true;
#else
	return false;
#endif
}

TArray<FString> UWSkillTreeAssetBuilder::DescribeDesigner(UObject* Blueprint)
{
	TArray<FString> Result;
#if WITH_EDITOR
	if (const auto* BP = Cast<UWidgetBlueprint>(Blueprint); BP && BP->WidgetTree)
	{
		TArray<UWidget*> Widgets;
		BP->WidgetTree->GetAllWidgets(Widgets);
		for (const UWidget* Widget : Widgets)
		{
			const auto* Text = Cast<UTextBlock>(Widget);
			Result.Add(Widget->GetName() + TEXT("|") + Widget->GetClass()->GetName() + TEXT("|") +
				(Text ? Text->GetText().ToString() : FString()));
		}
	}
#endif
	return Result;
}
