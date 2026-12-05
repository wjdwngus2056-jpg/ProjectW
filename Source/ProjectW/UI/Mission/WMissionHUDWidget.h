// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WMissionViewTypes.h"
#include "WMissionHUDWidget.generated.h"

class UTextBlock;

/** 값 스냅샷만 표시하는 UMG 계약. BP 자식으로 배치·표현을 교체할 수 있다. */
UCLASS(Blueprintable)
class PROJECTW_API UWMissionHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 연결 코드가 생성 직후와 값 변경 때 호출한다. 위젯은 원본 상태를 조회하지 않는다. */
	void ApplySnapshot(const FWMissionHUDView& Value);

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWMissionHUDView& Value);

	UPROPERTY(BlueprintReadOnly, Category="UI")
	FWMissionHUDView Snapshot;

	/** 네이티브 기본 배치의 교체 예시. 디자이너 트리가 있으면 해당 배치를 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category="UI")
	bool bCompactLayout = false;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ObjectiveText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> GuidanceText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> InteractionText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> HotbarText;
};
