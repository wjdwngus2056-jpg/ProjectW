// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCircleFocusPresenter.h"

#include "WBasicLoadoutWidget.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"
#include "ProjectW/UI/SkillTree/WCircleMenuWidget.h"

void UWCircleFocusPresenter::Initialize(UUserWidget* Screen, const TMap<FName, FName>& FocusWidgetNames)
{
	Reset();
	CircleHighlights.Empty();
	if (!Screen)
	{
		return;
	}
	for (const auto& Entry : FocusWidgetNames)
	{
		if (auto* Widget = Screen->GetWidgetFromName(Entry.Value))
		{
			CircleHighlights.Add(Entry.Key, Widget);
			Widget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UWCircleFocusPresenter::RegisterWidget(UWidget* Widget, FName CircleId)
{
	if (!Widget || CircleId.IsNone())
	{
		return;
	}
	if (auto* Item = Cast<UWItemSlotWidget>(Widget))
	{
		Item->OnCircleFocusChanged.AddUObject(this, &ThisClass::HoverChanged);
	}
	else if (auto* Skill = Cast<UWCircleSkillSlotWidget>(Widget))
	{
		Skill->OnCircleFocusChanged.AddUObject(this, &ThisClass::HoverChanged);
	}
	else if (auto* Basic = Cast<UWBasicSkillSlotWidget>(Widget))
	{
		Basic->OnCircleFocusChanged.AddUObject(this, &ThisClass::HoverChanged);
	}
	else
	{
		return;
	}
	Bindings.Add({ Widget, CircleId });
	// 열린 화면의 사본 갱신에서는 실제 포인터가 머무는 항목의 강조를 복원한다.
	if (Widget->IsHovered())
	{
		HoveredWidget = Widget;
	}
}

void UWCircleFocusPresenter::SetSelectedCircle(FName CircleId)
{
	SelectedCircle = CircleId;
	Refresh();
}

void UWCircleFocusPresenter::HoverChanged(UWidget* Source, bool bHovered)
{
	if (bHovered)
	{
		HoveredWidget = Source;
	}
	else if (HoveredWidget.Get() == Source)
	{
		// 이전 항목의 늦은 Leave가 새 항목의 강조를 지우지 않게 한다.
		HoveredWidget.Reset();
	}
	Refresh();
}

void UWCircleFocusPresenter::Refresh()
{
	FName FocusedCircle = SelectedCircle;
	if (const auto* Hovered = Bindings.FindByPredicate([this](const FBinding& Entry)
		{ return Entry.Widget.IsValid() && Entry.Widget == HoveredWidget; }))
	{
		FocusedCircle = Hovered->CircleId;
	}
	for (const auto& Entry : CircleHighlights)
	{
		if (auto* Widget = Entry.Value.Get())
		{
			Widget->SetVisibility(Entry.Key == FocusedCircle ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
	for (const auto& Entry : Bindings)
	{
		SetFocused(Entry.Widget.Get(), !FocusedCircle.IsNone() && Entry.CircleId == FocusedCircle);
	}
}

void UWCircleFocusPresenter::SetFocused(UWidget* Widget, bool bFocused)
{
	if (auto* Item = Cast<UWItemSlotWidget>(Widget))
	{
		Item->SetCircleFocused(bFocused);
	}
	else if (auto* Skill = Cast<UWCircleSkillSlotWidget>(Widget))
	{
		Skill->SetCircleFocused(bFocused);
	}
	else if (auto* Basic = Cast<UWBasicSkillSlotWidget>(Widget))
	{
		Basic->SetCircleFocused(bFocused);
	}
}

void UWCircleFocusPresenter::Reset()
{
	// 항목 재생성·메뉴 닫기에서 약한 참조와 델리게이트를 함께 정리한다.
	for (const auto& Entry : Bindings)
	{
		auto* Widget = Entry.Widget.Get();
		if (auto* Item = Cast<UWItemSlotWidget>(Widget))
		{
			Item->OnCircleFocusChanged.RemoveAll(this);
		}
		else if (auto* Skill = Cast<UWCircleSkillSlotWidget>(Widget))
		{
			Skill->OnCircleFocusChanged.RemoveAll(this);
		}
		else if (auto* Basic = Cast<UWBasicSkillSlotWidget>(Widget))
		{
			Basic->OnCircleFocusChanged.RemoveAll(this);
		}
		SetFocused(Widget, false);
	}
	for (const auto& Entry : CircleHighlights)
	{
		if (auto* Widget = Entry.Value.Get())
		{
			Widget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	Bindings.Empty();
	HoveredWidget.Reset();
	SelectedCircle = NAME_None;
}
