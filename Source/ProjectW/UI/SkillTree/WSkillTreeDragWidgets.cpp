// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeDragWidgets.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"

namespace
{
	UTextBlock* BuildLabel(UWidgetTree* Tree, UBorder*& Border)
	{
		Border = Tree->ConstructWidget<UBorder>();
		Border->SetPadding(FMargin(8));
		auto* Text = Tree->ConstructWidget<UTextBlock>();
		Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.94f, 0.88f, 0.7f)));
		Text->SetAutoWrapText(true);
		Text->SetJustification(ETextJustify::Center);
		Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		Border->SetContent(Text);
		Tree->RootWidget = Border;
		return Text;
	}
}

void UWSkillTreeNodeCard::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 노드 카드도 에디터에서 글꼴·색·패딩을 조정하는 같은 WBP 템플릿을 사용한다.
	Label = Cast<UTextBlock>(GetWidgetFromName(TEXT("NodeLabel")));
	TagLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("NodeTags")));
	Frame = Cast<UBorder>(GetWidgetFromName(TEXT("NodeFrame")));
}

void UWSkillTreeNodeCard::ApplySnapshot(const FWSkillTreeNodeView& Value)
{
	Snapshot = Value;
	// 값 전달은 Slate 생성보다 먼저 올 수 있으므로 저장된 Designer 연결점을 재확인한다.
	Frame = Cast<UBorder>(GetWidgetFromName(TEXT("NodeFrame")));
	Label = Cast<UTextBlock>(GetWidgetFromName(TEXT("NodeLabel")));
	TagLabel = Cast<UTextBlock>(GetWidgetFromName(TEXT("NodeTags")));
	if (!Frame || !Label)
		return;
	const TCHAR* State = TEXT("잠김");
	FLinearColor Color(0.08f, 0.11f, 0.12f);
	switch (Value.State)
	{
	case EWSkillNodeDisplayState::Affordable:
		State = TEXT("구매 가능");
		Color = FLinearColor(0.05f, 0.4f, 0.35f);
		break;
	case EWSkillNodeDisplayState::Learned:
		State = TEXT("습득");
		Color = FLinearColor(0.55f, 0.37f, 0.12f);
		break;
	case EWSkillNodeDisplayState::InsufficientCurrency:
		State = TEXT("재화 부족");
		Color = FLinearColor(0.23f, 0.19f, 0.14f);
		break;
	default: break;
	}
	Frame->SetBrushColor(Color);
	Label->SetText(FText::FromString(FString::Printf(TEXT("%s\n%s · %s\n비용 %lld%s"), *Value.DisplayName.ToString(),
		Value.bActive ? TEXT("액티브") : TEXT("패시브"), State, Value.Cost, Value.bEquipped ? TEXT(" · 장착 중") : TEXT(""))));
	SetToolTipText(Value.Description);
	if (TagLabel)
	{
		TagLabel->SetText(Value.TagText);
		TagLabel->SetVisibility(Value.TagText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

FReply UWSkillTreeNodeCard::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
		return Super::NativeOnMouseButtonDown(Geometry, Event);
	OnSelected.Broadcast(Snapshot.NodeId);
	if (Snapshot.bActive && Snapshot.State == EWSkillNodeDisplayState::Learned)
		return UWidgetBlueprintLibrary::DetectDragIfPressed(Event, this, EKeys::LeftMouseButton).NativeReply;
	return FReply::Handled();
}

void UWSkillTreeNodeCard::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation)
{
	if (!Snapshot.bActive || Snapshot.State != EWSkillNodeDisplayState::Learned)
		return;
	auto* Drag = NewObject<UWSkillDragOperation>(this);
	Drag->Request = Snapshot.Drag;
	Drag->EligibleTargets = Snapshot.EligibleTargets;
	// 원본 카드는 그대로 두고 시각 사본만 끈다. 범위 밖·취소·실패에는 원상 복구 작업도 필요 없다.
	auto* Visual = CreateWidget<UWSkillTreeNodeCard>(GetOwningPlayer(), GetClass());
	Visual->ApplySnapshot(Snapshot);
	Visual->SetDesiredSizeInViewport(FVector2D(220, 96));
	Visual->SetVisibility(ESlateVisibility::HitTestInvisible);
	Drag->DefaultDragVisual = Visual;
	Drag->Pivot = EDragPivot::CenterCenter;
	Operation = Drag;
	OnDragStarted.Broadcast(Drag);
}

void UWSkillTreeEquipSlot::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UBorder* Border = nullptr;
	Label = BuildLabel(WidgetTree, Border);
	Frame = Border;
}

void UWSkillTreeEquipSlot::ApplySnapshot(const FWSkillTreeSlotView& Value)
{
	Snapshot = Value;
	Frame->SetBrushColor(FLinearColor(0.04f, 0.19f, 0.19f));
	Label->SetText(FText::FromString(Value.Label.ToString() + TEXT("\n") + Value.AbilityName.ToString()));
}

void UWSkillTreeEquipSlot::NativeOnDragEnter(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	Super::NativeOnDragEnter(Geometry, Event, Operation);
	if (const auto* Drag = Cast<UWSkillDragOperation>(Operation))
		Frame->SetBrushColor(Drag->PreviewSlot == Snapshot.Slot ? FLinearColor(0.12f, 0.5f, 0.35f) : FLinearColor(0.5f, 0.12f, 0.1f));
}

void UWSkillTreeEquipSlot::NativeOnDragLeave(const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	Super::NativeOnDragLeave(Event, Operation);
	Frame->SetBrushColor(FLinearColor(0.04f, 0.19f, 0.19f));
}

bool UWSkillTreeEquipSlot::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	Frame->SetBrushColor(FLinearColor(0.04f, 0.19f, 0.19f));
	if (const auto* Drag = Cast<UWSkillDragOperation>(Operation))
	{
		OnEquipRequested.Broadcast(Drag->Request, Snapshot.Slot);
		return true;
	}
	return false;
}
