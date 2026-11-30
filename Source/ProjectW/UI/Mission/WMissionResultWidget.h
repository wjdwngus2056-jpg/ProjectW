// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WMissionViewTypes.h"
#include "WMissionResultWidget.generated.h"

class UTextBlock;
class UButton;

DECLARE_MULTICAST_DELEGATE(FWUIReturnRequested);

/** 결과 값만 표시하고 복귀 의도를 UI 연결 코드에 전달한다. 게임플레이를 참조하지 않는다. */
UCLASS(Blueprintable)
class PROJECTW_API UWMissionResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplySnapshot(const FWMissionResultView& Value);

	FWUIReturnRequested OnReturnRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWMissionResultView& Value);

	/** 교체 BP의 사용자 버튼도 같은 요청 경로를 사용한다. */
	UFUNCTION(BlueprintCallable, Category="UI")
	void RequestReturn();

	UPROPERTY(BlueprintReadOnly, Category="UI")
	FWMissionResultView Snapshot;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ResultText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UButton> ReturnButton;
};
