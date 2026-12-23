// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeAssetBuilder.h"

#if WITH_EDITOR
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorUtils.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Engine/Font.h"
#include "Engine/Engine.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ProjectW/UI/SkillTree/WSkillTreeWidget.h"
#include "ProjectW/UI/Mission/WMissionHUDWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

namespace
{
	void RegisterNewDesignerWidgets(UWidgetBlueprint* BP)
	{
		// UE 5.8은 기존 BP에 추가한 위젯도 변수 GUID 등록을 요구한다. 기존 식별자는 보존한다.
		TArray<UWidget*> Widgets;
		BP->WidgetTree->GetAllWidgets(Widgets);
		for (const UWidget* Widget : Widgets)
			if (!BP->WidgetVariableNameToGuidMap.Contains(Widget->GetFName()))
				BP->OnVariableAdded(Widget->GetFName());
	}

	void PlaceDesignerWidget(UCanvasPanel* Panel, UWidget* Child, FVector2D Position, FVector2D Size, int32 Z = 0)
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
		// C++ 메모리 전용 CompositeFont 대신 재로드 가능한 UFont를 Designer에 저장한다.
		Widget->SetFont(FSlateFontInfo(LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")), Size, TEXT("Regular")));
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
	if (Kind == TEXT("RuneLink"))
	{
		// 광륜·중심선의 계층을 에셋에 저장한다. 런타임은 활성 여부와 끝점만 전달한다.
		auto* Root = Tree->ConstructWidget<UOverlay>();
		Tree->RootWidget = Root;
		auto AddLine = [Tree](UOverlay* Panel, FName Name, float Thickness, FLinearColor Color)
		{
			auto* Box = Tree->ConstructWidget<USizeBox>();
			Box->SetHeightOverride(Thickness);
			auto* Slot = Panel->AddChildToOverlay(Box);
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Center);
			auto* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.TintColor = Color;
			Image->SetBrush(Brush);
			Box->SetContent(Image);
		};
		AddLine(Root, TEXT("InactiveLine"), 2, FLinearColor(0.2f, 0.3f, 0.31f, 0.6f));
		auto* Glow = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ActiveGlow"));
		Root->AddChildToOverlay(Glow);
		AddLine(Glow, TEXT("OuterGlow"), 16, FLinearColor(0.1f, 0.95f, 0.85f, 0.12f));
		AddLine(Glow, TEXT("InnerGlow"), 7, FLinearColor(0.18f, 1, 0.9f, 0.45f));
		AddLine(Glow, TEXT("Core"), 2, FLinearColor(0.85f, 1, 0.8f, 1));
	}
	else if (Kind == TEXT("CircleSkill") || Kind == TEXT("RuneSocket"))
	{
		const bool bSkill = Kind == TEXT("CircleSkill");
		auto* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
		Frame->SetPadding(FMargin(4));
		Tree->RootWidget = Frame;
		auto* Scale = Tree->ConstructWidget<UScaleBox>();
		Frame->SetContent(Scale);
		auto* Size = Tree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(bSkill ? 180 : 106);
		Size->SetHeightOverride(bSkill ? 80 : 72);
		Scale->SetContent(Size);
		auto* Overlay = Tree->ConstructWidget<UOverlay>();
		Size->SetContent(Overlay);
		auto* Rows = Tree->ConstructWidget<UVerticalBox>();
		Overlay->AddChildToOverlay(Rows);
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("Label"), TEXT(""), bSkill ? 14 : 10));
		if (bSkill)
		{
			auto* Tags = Label(Tree, TEXT("TagLabel"), TEXT(""), 12);
			Tags->SetColorAndOpacity(FLinearColor(0.4f, 0.94f, 0.9f));
			Rows->AddChildToVerticalBox(Tags);
		}
		else
		{
			auto* Content = Tree->ConstructWidget<UHorizontalBox>();
			Rows->AddChildToVerticalBox(Content);
			auto* IconSize = Tree->ConstructWidget<USizeBox>();
			IconSize->SetWidthOverride(22);
			IconSize->SetHeightOverride(22);
			Content->AddChildToHorizontalBox(IconSize);
			IconSize->SetContent(Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ItemIcon")));
			Content->AddChildToHorizontalBox(Label(Tree, TEXT("ItemName"), TEXT(""), 12));
			Rows->AddChildToVerticalBox(Label(Tree, TEXT("RarityLabel"), TEXT(""), 10));
			Rows->AddChildToVerticalBox(Label(Tree, TEXT("EmptyLabel"), TEXT("비어 있음"), 12));
			Rows->AddChildToVerticalBox(Label(Tree, TEXT("LockedLabel"), TEXT("잠김"), 12));
			auto* Mark = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ActiveMark"));
			FSlateBrush Brush;
			Brush.DrawAs = ESlateBrushDrawType::Box;
			Brush.TintColor = FLinearColor(0.2f, 1, 0.8f);
			Mark->SetBrush(Brush);
			auto* MarkSize = Tree->ConstructWidget<USizeBox>();
			MarkSize->SetWidthOverride(6);
			MarkSize->SetHeightOverride(6);
			MarkSize->SetContent(Mark);
			auto* MarkSlot = Overlay->AddChildToOverlay(MarkSize);
			MarkSlot->SetHorizontalAlignment(HAlign_Right);
			MarkSlot->SetVerticalAlignment(VAlign_Top);
		}
	}
	else if (Kind == TEXT("ItemSlot"))
	{
		// 테스트용 임시 아이템 항목. 최초 저장 뒤 크기·문구·글꼴·색은 Designer에서 편집한다.
		auto* Frame = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
		Frame->SetPadding(FMargin(3));
		Tree->RootWidget = Frame;
		auto* Scale = Tree->ConstructWidget<UScaleBox>();
		Frame->SetContent(Scale);
		auto* Size = Tree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(200);
		Size->SetHeightOverride(96);
		Scale->SetContent(Size);
		auto* Rows = Tree->ConstructWidget<UVerticalBox>();
		Size->SetContent(Rows);
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("Label"), TEXT("보관"), 12));
		auto* Content = Tree->ConstructWidget<UHorizontalBox>();
		Rows->AddChildToVerticalBox(Content);
		auto* IconSize = Tree->ConstructWidget<USizeBox>();
		IconSize->SetWidthOverride(44);
		IconSize->SetHeightOverride(44);
		Content->AddChildToHorizontalBox(IconSize);
		auto* Icon = Tree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ItemIcon"));
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		IconSize->SetContent(Icon);
		auto* Name = Label(Tree, TEXT("ItemName"), TEXT("강화석"), 16);
		Content->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("RarityLabel"), TEXT("등급"), 12));
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("EmptyLabel"), TEXT("비어 있음"), 14));
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("LockedLabel"), TEXT("잠김"), 14));
	}
	else if (Kind == TEXT("Card"))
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
		PlaceDesignerWidget(Layout, Label(Tree, TEXT("Header"), TEXT("소방군 · 술법과 수련 [K]"), 26), {26, 18}, {1300, 44});
		PlaceDesignerWidget(Layout, Label(Tree, TEXT("LoadoutHelp"), TEXT("써클에 술법을 장착하고 단축바에 배정해 사용합니다."), 17), {26, 65}, {1300, 30});
		auto* Circles = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CirclePanel"));
		PlaceDesignerWidget(Layout, Circles, {16, 106}, {550, 530});
		auto* Right = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RightPanel"));
		PlaceDesignerWidget(Layout, Right, {590, 108}, {800, 570});
		auto* Bar = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("BarPanel"));
		PlaceDesignerWidget(Layout, Bar, {26, 680}, {1360, 126});
		auto* Highlight = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Highlight"));
		PlaceDesignerWidget(Layout, Highlight, {0, 0}, {1420, 840}, 10000);
		Highlight->SetVisibility(ESlateVisibility::HitTestInvisible);
		PlaceDesignerWidget(Layout, Label(Tree, TEXT("PrototypeHelp"), TEXT("테스트용 임시 UI · 수치와 비용은 조정 가능한 초안 · [I/K] 또는 [Esc] 닫기"), 14), {26, 812}, {1360, 26});
		PlaceDesignerWidget(Right, Label(Tree, TEXT("CurrencyText"), TEXT("임무 보상 재화 · 영구 진행"), 20), {0, 0}, {790, 38});
		const TCHAR* Names[] = { TEXT("멸화"), TEXT("구명"), TEXT("무예"), TEXT("병법") };
		for (int32 Index = 0; Index < 4; ++Index)
			PlaceDesignerWidget(Right, Button(Tree, FName(*FString::Printf(TEXT("Branch%d"), Index)), Names[Index]), {Index * 112.0, 44}, {100, 38});
		auto* Graph = Tree->ConstructWidget<UWSkillTreeGraphWidget>(ChildTemplate.Get(), TEXT("SkillGraph"));
		PlaceDesignerWidget(Right, Graph, {0, 98}, {470, 370});
		PlaceDesignerWidget(Right, Label(Tree, TEXT("DetailText"), TEXT("노드를 선택하면 효과와 선행 조건을 확인합니다."), 17), {490, 98}, {300, 370});
		PlaceDesignerWidget(Right, Label(Tree, TEXT("StatusText"), TEXT(""), 15), {0, 472}, {790, 52});
		PlaceDesignerWidget(Right, Button(Tree, TEXT("PurchaseButton"), TEXT("배우기 / 강화")), {0, 532}, {190, 38});
		PlaceDesignerWidget(Right, Button(Tree, TEXT("CloseButton"), TEXT("닫기")), {210, 532}, {100, 38});
	}
	else
		return false;
	RegisterNewDesignerWidgets(BP);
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
				(Text ? Text->GetText().ToString() : FString()) +
				(Text ? TEXT("|Font=") + GetPathNameSafe(Text->GetFont().FontObject) : FString()));
			if (const auto* Graph = Cast<UWSkillTreeGraphWidget>(Widget))
			{
				const auto* Property = FindFProperty<FClassProperty>(Graph->GetClass(), TEXT("NodeCardClass"));
				Result.Add(TEXT("GraphTemplate|") + GetPathNameSafe(Property->GetObjectPropertyValue_InContainer(Graph)));
			}
		}
	}
#endif
	return Result;
}

bool UWSkillTreeAssetBuilder::ReplaceDesignerWidget(UObject* Blueprint, FName WidgetName, TSubclassOf<UWidget> WidgetClass)
{
#if WITH_EDITOR
	auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	auto* Old = BP && BP->WidgetTree ? BP->WidgetTree->FindWidget(WidgetName) : nullptr;
	if (!Old || !WidgetClass)
		return false;
	if (Old->GetClass() == WidgetClass.Get())
		return true;
	// 엔진의 교체 절차로 바인딩 이름·기존 Canvas 슬롯과 편집 참조를 유지한다.
	FWidgetBlueprintEditorUtils::ReplaceWidgets(BP, { Old }, WidgetClass.Get(),
		FWidgetBlueprintEditorUtils::EReplaceWidgetNamingMethod::MaintainNameAndReferencesForUnmatchingClass);
	const auto* Replaced = BP->WidgetTree->FindWidget(WidgetName);
	return Replaced && Replaced->GetClass() == WidgetClass.Get();
#else
	return false;
#endif
}

bool UWSkillTreeAssetBuilder::UpgradeRunePresentation(UObject* Blueprint, FName Kind)
{
#if WITH_EDITOR
	auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	if (!BP || !BP->WidgetTree)
		return false;
	UWidgetTree* Tree = BP->WidgetTree;
	if (Kind == TEXT("Item"))
	{
		if (Tree->FindWidget(TEXT("TagLabel")))
			return true;
		auto* Frame = Cast<UBorder>(Tree->FindWidget(TEXT("Frame")));
		auto* Scale = Frame ? Cast<UScaleBox>(Frame->GetContent()) : nullptr;
		auto* Size = Scale ? Cast<USizeBox>(Scale->GetContent()) : nullptr;
		auto* Rows = Size ? Cast<UVerticalBox>(Size->GetContent()) : nullptr;
		if (!Rows)
			return false;
		BP->Modify();
		Size->SetWidthOverride(232);
		Size->SetHeightOverride(104);
		auto* Tags = Label(Tree, TEXT("TagLabel"), TEXT(""), 12);
		Tags->SetColorAndOpacity(FLinearColor(0.4f, 0.94f, 0.9f));
		Rows->AddChildToVerticalBox(Tags);
		Rows->AddChildToVerticalBox(Label(Tree, TEXT("EffectStateLabel"), TEXT(""), 12));
	}
	else if (Kind == TEXT("Node"))
	{
		if (Tree->FindWidget(TEXT("NodeTags")))
			return true;
		auto* Frame = Cast<UBorder>(Tree->FindWidget(TEXT("NodeFrame")));
		auto* Existing = Frame ? Cast<UTextBlock>(Frame->GetContent()) : nullptr;
		if (!Existing)
			return false;
		BP->Modify();
		Existing->RemoveFromParent();
		auto* Rows = Tree->ConstructWidget<UVerticalBox>();
		Frame->SetContent(Rows);
		Rows->AddChildToVerticalBox(Existing);
		auto* Tags = Label(Tree, TEXT("NodeTags"), TEXT(""), 12);
		Tags->SetColorAndOpacity(FLinearColor(0.4f, 0.94f, 0.9f));
		Rows->AddChildToVerticalBox(Tags);
	}
	else
		return false;
	RegisterNewDesignerWidgets(BP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
	return true;
#else
	return false;
#endif
}

bool UWSkillTreeAssetBuilder::ImportDisplayText(UObject* Table, const FString& SourceFile)
{
#if WITH_EDITOR
	if (auto* Strings = Cast<UStringTable>(Table))
	{
		Strings->Modify();
		Strings->GetMutableStringTable()->SetNamespace(TEXT("ProjectW.EnhancementUI"));
		return Strings->GetMutableStringTable()->ImportStringsFromCSVFile(SourceFile);
	}
#endif
	return false;
}

FString UWSkillTreeAssetBuilder::ExportDisplayText(UObject* Table)
{
#if WITH_EDITOR
	if (const auto* Strings = Cast<UStringTable>(Table))
		return Strings->GetStringTable()->ExportStringsToCSVString();
#endif
	return FString();
}

bool UWSkillTreeAssetBuilder::RepairDesignerReferences(UObject* Blueprint, TSubclassOf<UUserWidget> NodeTemplate)
{
#if WITH_EDITOR
	auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (!BP || !BP->WidgetTree || !Font || !NodeTemplate || !NodeTemplate->IsChildOf(UWSkillTreeNodeCard::StaticClass()))
		return false;
	TArray<UWidget*> Widgets;
	BP->WidgetTree->GetAllWidgets(Widgets);
	for (UWidget* Widget : Widgets)
	{
		if (auto* Text = Cast<UTextBlock>(Widget))
		{
			auto Info = Text->GetFont();
			if (!Info.FontObject)
			{
				Text->Modify();
				Info.FontObject = Font;
				Info.CompositeFont.Reset();
				Text->SetFont(Info);
			}
		}
		if (auto* Graph = Cast<UWSkillTreeGraphWidget>(Widget))
		{
			auto* Property = FindFProperty<FClassProperty>(Graph->GetClass(), TEXT("NodeCardClass"));
			if (!Property->GetObjectPropertyValue_InContainer(Graph))
			{
				Graph->Modify();
				Property->SetObjectPropertyValue_InContainer(Graph, NodeTemplate.Get());
			}
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
	return true;
#else
	return false;
#endif
}

TArray<FString> UWSkillTreeAssetBuilder::ValidateRuntimeDisplay(UObject* Blueprint, UDataTable* NodeTable)
{
	TArray<FString> Errors;
#if WITH_EDITOR
	const auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	if (!BP || !BP->GeneratedClass || !NodeTable || NodeTable->GetRowStruct() != FWSkillTreeNode::StaticStruct())
	{
		Errors.Add(TEXT("Runtime display audit requires saved widget and node definitions"));
		return Errors;
	}
	// 임시 LocalPlayer/월드만 만들며 영구 진행 Subsystem과 사용자 저장은 생성하지 않는다.
	auto* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	World->BeginPlay();
	auto* Controller = World->SpawnActor<APlayerController>();
	// GameInstance의 정식 추가 경로를 쓰지 않아 진행 Subsystem·사용자 저장을 초기화하지 않는다.
	auto* Player = NewObject<ULocalPlayer>(GEngine);
	Controller->SetPlayer(Player);
	auto* Widget = CreateWidget<UWSkillTreeWidget>(Controller, BP->GeneratedClass.Get());
	if (!Widget)
		Errors.Add(TEXT("Cannot create saved SkillTree widget"));
	else
	{
		// Commandlet에는 SlateApplication이 없으므로 화면 생성 없이 실제 UObject 연결·값 적용을 검사한다.
		FWSkillTreeView View;
		View.bReady = true;
		for (const auto& Entry : NodeTable->GetRowMap())
		{
			const auto& Definition = *reinterpret_cast<const FWSkillTreeNode*>(Entry.Value);
			FWSkillTreeNodeView Node;
			Node.NodeId = Definition.NodeId;
			Node.Branch = Definition.Branch;
			Node.DisplayName = Definition.DisplayName;
			Node.Description = Definition.Description;
			Node.Cost = Definition.Cost;
			Node.Position = Definition.Position;
			Node.Prerequisites = Definition.Prerequisites;
			View.Nodes.Add(Node);
		}
		Widget->ApplySnapshot(View);
		auto* Graph = Cast<UWSkillTreeGraphWidget>(Widget->GetWidgetFromName(TEXT("SkillGraph")));
		auto* Canvas = Graph ? Cast<UCanvasPanel>(Graph->GetWidgetFromName(TEXT("NodesCanvas"))) : nullptr;
		const auto* Currency = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("CurrencyText")));
		if (!Canvas || Canvas->GetChildrenCount() != 5 || !Currency || !Currency->GetText().ToString().Contains(TEXT("0")))
			Errors.Add(TEXT("Runtime snapshot did not refresh the saved Designer bindings"));
		for (int32 Branch = 0; Branch < 4; ++Branch)
		{
			if (Graph)
				Graph->ApplyNodes(View.Nodes, static_cast<EWSkillTreeBranch>(Branch));
			if (!Canvas || Canvas->GetChildrenCount() != 5)
				Errors.Add(FString::Printf(TEXT("Branch %d did not build five cards"), Branch));
			if (Canvas)
				for (UWidget* Child : Canvas->GetAllChildren())
				{
					const auto* Card = Cast<UUserWidget>(Child);
					const auto* Label = Card ? Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("NodeLabel"))) : nullptr;
					if (!Label || Label->GetText().IsEmpty() || !Label->GetFont().FontObject || !Label->GetFont().HasValidFont())
						Errors.Add(TEXT("Runtime card label or persistent font is missing"));
				}
		}
		Widget->RemoveFromParent();
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
#endif
	return Errors;
}

TArray<FString> UWSkillTreeAssetBuilder::ValidateHUDVitalsBinding(UObject* Blueprint)
{
	TArray<FString> Errors;
#if WITH_EDITOR
	const auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	if (!BP || !BP->GeneratedClass || !BP->GeneratedClass->IsChildOf(UWMissionHUDWidget::StaticClass()))
	{
		Errors.Add(TEXT("체력 표시 검사는 저장된 HUD 위젯이 필요합니다."));
		return Errors;
	}

	// 사용자 Pawn·미션·로컬 진행 Subsystem 대신 빈 월드와 표시용 컨트롤러만 사용한다.
	auto* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	auto* Controller = World->SpawnActor<APlayerController>();
	Controller->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	auto* HUD = CreateWidget<UWMissionHUDWidget>(Controller, BP->GeneratedClass.Get());
	auto* Image = HUD ? Cast<UWThemeImage>(HUD->GetWidgetFromName(TEXT("VitalsImage"))) : nullptr;
	if (!Image)
	{
		Errors.Add(TEXT("저장된 HUD의 체력 Image 연결이 없습니다."));
	}
	else
	{
		FWMissionHUDView View;
		View.bHasHealth = true;
		View.MaxHealth = 100;
		View.HealthSourceRevision = 1;
		for (float Health : {100.0f, 80.0f, 25.0f, 0.0f, 60.0f})
		{
			// Slate 생성/속성 동기화가 브러시를 교체하는 지점을 재현한다. 게임 피해는 주지 않는다.
			Image->SynchronizeProperties();
			View.Health = Health;
			HUD->ApplySnapshot(View);
			const auto* Visible = Cast<UMaterialInstanceDynamic>(Image->GetBrush().GetResourceObject());
			float Displayed = -1;
			if (!Visible || !Visible->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Health")), Displayed) ||
				!FMath::IsNearlyEqual(Displayed, Health / View.MaxHealth))
			{
				Errors.Add(FString::Printf(TEXT("브러시 재설정 후 체력 불일치: 입력 %.0f, 표시 %.3f"), Health, Displayed));
			}
		}
		HUD->RemoveFromParent();
	}
	Instance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
#endif
	return Errors;
}
