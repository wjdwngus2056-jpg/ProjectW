// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "WBasicLoadoutWidget.generated.h"

class UButton;
class UTextBlock;
class UImage;
class UPanelWidget;

/** 화면에는 정의 포인터 대신 표시값과 안정 ID만 전달한다. */
struct FWBasicSlotView
{
	FName WidgetName;
    FName RequestId;
	FText Name, Key, Detail, Tooltip;
	TSoftObjectPtr<UTexture2D> Icon;
	bool bEnabled = true;
};

struct FWBasicLoadoutView
{
	TArray<FWBasicSlotView> Slots, Candidates;
	FName TargetId;
	FText Guidance, PickerTitle, Result;
	bool bPickerOpen = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FWBasicSlotClicked, FName);
DECLARE_MULTICAST_DELEGATE_TwoParams(FWBasicChosen, FName, FName);

/** 큰 기본형 슬롯과 후보 항목의 공통 Designer 연결점. 클릭은 ID 요청만 만든다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWBasicSkillSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWBasicSlotView& View);
	FWBasicSlotClicked OnClicked;
	void ApplyCooldown(float Remaining);

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void Clicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SelectButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SkillName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> InputKey;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> SkillIcon;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> CooldownText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UWidget> CooldownShade;

    UPROPERTY(EditDefaultsOnly, Category="UI")
    bool bShowFullName = false;

	FName RequestId;
};

/** 심장·동심원·슬롯 배치는 저장 WBP가 소유한다. C++은 스냅샷과 후보 목록만 연결한다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWBasicLoadoutWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWBasicLoadoutView& View);
	FWBasicSlotClicked OnSlotRequested;
	FWBasicChosen OnBasicRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	UFUNCTION()
	void ClosePicker();
	void Choose(FName BasicId);

	UPROPERTY(EditDefaultsOnly, Category = "Loadout")
	TSubclassOf<UWBasicSkillSlotWidget> CandidateClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PickerCloseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PickerPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CandidateList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GuidanceText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PickerTitle;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ResultText;

	FName TargetId;
};
