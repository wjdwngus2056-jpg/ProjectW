// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WCircleFocusPresenter.generated.h"

class UUserWidget;
class UWidget;

DECLARE_MULTICAST_DELEGATE_TwoParams(FWCircleFocusChanged, UWidget*, bool);

/** I/K의 표시용 연결 강조만 공유한다. 써클 관계는 전달된 ID로 읽고 장착 규칙은 판단하지 않는다. */
UCLASS(Transient)
class PROJECTW_API UWCircleFocusPresenter : public UObject
{
	GENERATED_BODY()

public:
	/** 사본을 교체하기 전에 이전 항목의 구독·강조를 정리한다. 배치는 Designer가 제공한다. */
	void Initialize(UUserWidget* Screen, const TMap<FName, FName>& FocusWidgetNames);
	void RegisterWidget(UWidget* Widget, FName CircleId);
	void SetSelectedCircle(FName CircleId);
	void Reset();

private:
	void HoverChanged(UWidget* Source, bool bHovered);
	void Refresh();
	void SetFocused(UWidget* Widget, bool bFocused);

	struct FBinding
	{
		TWeakObjectPtr<UWidget> Widget;
		FName CircleId;
	};

	TArray<FBinding> Bindings;
	TMap<FName, TWeakObjectPtr<UWidget>> CircleHighlights;
	TWeakObjectPtr<UWidget> HoveredWidget;
	FName SelectedCircle;
};
