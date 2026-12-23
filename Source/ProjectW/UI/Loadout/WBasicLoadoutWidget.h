// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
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
	uint8 EnhancementStage = 0;
	bool bSelected = false;
	bool bEnabled = true;
};

struct FWBasicLoadoutView
{
	TArray<FWBasicSlotView> Slots, Candidates;
	TArray<FWBasicSlotView> Summaries;
	TArray<FWItemSlotView> RuneSockets;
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

	UFUNCTION()
	void Hovered();

	UFUNCTION()
	void Unhovered();
	void RefreshHighlight();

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

	/** 배치와 리소스는 Designer/테마가 소유하고 이 연결점에는 단계만 전달한다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWThemeImage> EnhancementFrame;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HoverFrame;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectionMark;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Frame")
	EWUIBrush BaseFrameRole = EWUIBrush::SpellRoundBase;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Frame")
	EWUIBrush FirstFrameRole = EWUIBrush::SpellRoundTier1;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Frame")
	EWUIBrush SecondFrameRole = EWUIBrush::SpellRoundTier2;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> CooldownText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UWidget> CooldownShade;

    UPROPERTY(EditDefaultsOnly, Category="UI")
    bool bShowFullName = false;

	FName RequestId;
	bool bHovered = false;
	bool bSelected = false;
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

	UPROPERTY(EditDefaultsOnly, Category = "Loadout")
	TSubclassOf<UWBasicSkillSlotWidget> SummaryClass;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> SummaryList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SummaryPanel;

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
