// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionHUDWidget.h"
#include "WMissionResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

namespace
{
	// 기본 UMG 배치도 값 계약과 분리한다. BP 디자이너 트리가 있으면 생성하지 않는다.
	UVerticalBox* BuildPanel(UWidgetTree* Tree, float Width, bool bCentered)
	{
		auto* Canvas = Tree->ConstructWidget<UCanvasPanel>();
		Tree->RootWidget = Canvas;
		auto* Border = Tree->ConstructWidget<UBorder>();
		Border->SetBrushColor(FLinearColor(0.015f, 0.025f, 0.04f, 0.94f));
		Border->SetPadding(FMargin(24));
		auto* Slot = Canvas->AddChildToCanvas(Border);
		Slot->SetAutoSize(true);
		Slot->SetAnchors(bCentered ? FAnchors(0.5f) : FAnchors(0));
		Slot->SetAlignment(bCentered ? FVector2D(0.5f, 0.5f) : FVector2D::ZeroVector);
		Slot->SetPosition(bCentered ? FVector2D::ZeroVector : FVector2D(24, 24));
		auto* Size = Tree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Border->SetContent(Size);
		auto* Lines = Tree->ConstructWidget<UVerticalBox>();
		Size->SetContent(Lines);
		return Lines;
	}

	UTextBlock* AddText(UWidgetTree* Tree, UVerticalBox* Lines, FName Name, int32 FontSize)
	{
		auto* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSize));
		Text->SetAutoWrapText(true);
		Lines->AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 4));
		return Text;
	}
}

void UWMissionHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree->RootWidget)
	{
		auto* Lines = BuildPanel(WidgetTree, bCompactLayout ? 550 : 760, false);
		HealthText = AddText(WidgetTree, Lines, TEXT("HealthText"), bCompactLayout ? 20 : 24);
		ObjectiveText = AddText(WidgetTree, Lines, TEXT("ObjectiveText"), 20);
		GuidanceText = AddText(WidgetTree, Lines, TEXT("GuidanceText"), 18);
		InteractionText = AddText(WidgetTree, Lines, TEXT("InteractionText"), 20);
		InteractionText->SetColorAndOpacity(FSlateColor(FLinearColor(0.25f, 1, 0.7f)));
		// 메뉴를 닫아도 현재 키/스킬 대응을 확인하는 테스트용 표시다. 판정이나 입력은 소유하지 않는다.
		HotbarText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HotbarText"));
		HotbarText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 19));
		HotbarText->SetAutoWrapText(true);
		HotbarText->SetJustification(ETextJustify::Center);
		auto* HotbarLayout = CastChecked<UCanvasPanel>(WidgetTree->RootWidget)->AddChildToCanvas(HotbarText);
		HotbarLayout->SetAnchors(FAnchors(0.5f, 1));
		HotbarLayout->SetAlignment({0.5f, 1});
		HotbarLayout->SetPosition({0, -25});
		HotbarLayout->SetSize({1100, 80});
	}
	// HUD의 빈 영역과 문구는 마우스 조준·공격 입력을 가로채지 않는다.
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UWMissionHUDWidget::ApplySnapshot(const FWMissionHUDView& Value)
{
	Snapshot = Value;
	if (HealthText)
		HealthText->SetText(Value.bHasHealth ? FText::FromString(FString::Printf(TEXT("체력 %.0f / %.0f"), Value.Health, Value.MaxHealth)) : FText::FromString(TEXT("플레이어 연결 대기 중")));
	if (ObjectiveText)
		ObjectiveText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  필수 목표 %d / %d"), *Value.MissionId.ToString(), Value.CompletedObjectives, Value.RequiredObjectives)));
	if (GuidanceText)
		GuidanceText->SetText(Value.Guidance);
	if (InteractionText)
		InteractionText->SetText(Value.Interaction);
	if (HotbarText)
		HotbarText->SetText(Value.Hotbar);
	OnSnapshotChanged(Snapshot);
}

void UWMissionResultWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (!WidgetTree->RootWidget)
	{
		auto* Lines = BuildPanel(WidgetTree, 640, true);
		ResultText = AddText(WidgetTree, Lines, TEXT("ResultText"), 30);
		DetailText = AddText(WidgetTree, Lines, TEXT("DetailText"), 20);
		ReturnButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ReturnButton"));
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 22));
		Label->SetText(FText::FromString(TEXT("소방군 거점로 복귀 / 이동 재시도 [R]")));
		ReturnButton->SetContent(Label);
		Lines->AddChildToVerticalBox(ReturnButton)->SetPadding(FMargin(0, 20, 0, 0));
	}
	// 루트의 빈 공간은 통과시키고 버튼만 입력을 받는다.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (ReturnButton)
		ReturnButton->OnClicked.AddDynamic(this, &ThisClass::RequestReturn);
}

void UWMissionResultWidget::ApplySnapshot(const FWMissionResultView& Value)
{
	Snapshot = Value;
	if (ResultText)
		ResultText->SetText(FText::FromString(Value.bSucceeded ? TEXT("미션 완료") : TEXT("미션 실패")));
	if (DetailText)
		DetailText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  목표 %d / %d  |  임무 보상 재화 +%lld\n%s\n%s\n%s"),
			*Value.MissionId.ToString(), Value.CompletedObjectives, Value.RequiredObjectives,
			Value.CurrencyReward,
			*Value.Message.ToString(), *Value.ReturnStatus.ToString(), *Value.TravelError.ToString())));
	if (ReturnButton)
		ReturnButton->SetIsEnabled(Value.bCanReturn);
	OnSnapshotChanged(Snapshot);
}

void UWMissionResultWidget::RequestReturn()
{
	// 표시 값은 수정하지 않는다. 최종 허용 조건은 요청을 받은 도메인이 다시 판정한다.
	if (Snapshot.bCanReturn)
		OnReturnRequested.Broadcast();
}
