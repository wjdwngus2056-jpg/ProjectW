// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WMenuWidget.generated.h"

DECLARE_MULTICAST_DELEGATE(FWMenuCloseRequested);

/** 등록 메뉴의 최소 공통 계약. 게임 상태를 소유하지 않고 닫기 요청만 전달한다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="UI")
	void RequestClose();

	FWMenuCloseRequested OnCloseRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
};
