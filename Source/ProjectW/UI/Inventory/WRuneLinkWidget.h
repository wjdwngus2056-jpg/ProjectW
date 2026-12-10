// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Blueprint/UserWidget.h"
#include "WRuneLinkWidget.generated.h"

/** 도메인이 판정한 연결을 표시한다. 선의 색·두께·광륜은 UMG Designer에서 편집한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWRuneLinkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyState(bool bActive);
	bool IsActive() const { return bConnected; }

protected:
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> ActiveGlow;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> InactiveLine;

private:
	bool bConnected = false;
};
