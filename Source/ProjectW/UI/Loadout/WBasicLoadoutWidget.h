// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "WCircleFocusPresenter.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "WBasicLoadoutWidget.generated.h"

class UButton;
class UTextBlock;
class UImage;
class UPanelWidget;
class UMaterialInstanceDynamic;

/** 화면에는 정의 포인터 대신 표시값과 안정 ID만 전달한다. */
struct FWBasicSlotView
{
	FName WidgetName;
    FName RequestId;
	FName CircleId;
	FText Name, Key, Detail, Tooltip;
	FText EquippedLabel;
	TSoftObjectPtr<UTexture2D> Icon;
	uint8 EnhancementStage = 0;
	bool bSelected = false;
	bool bEquipped = false;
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
	FWCircleFocusChanged OnCircleFocusChanged;
	void SetCircleFocused(bool bFocused);
	/** 확정 잔량과 시작 총시간을 전달받아 표시한다. 시전 가능 여부는 계산하지 않는다. */
	void ApplyCooldown(float Remaining, float Duration);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

private:
	UFUNCTION()
	void Clicked();

	UFUNCTION()
	void Hovered();

	UFUNCTION()
	void Unhovered();
	void RefreshHighlight();
	void RefreshCooldownVisual(float Remaining);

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

	/** 현재 장착과 편집 대상으로 고른 써클은 서로 다른 표시다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EquippedMark;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EquippedText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> CircleHighlight;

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

	/** 짧은 기본공격은 마스크만 표시해 숫자가 반복해서 깜박이지 않게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Cooldown", meta = (ClampMin = "0.0"))
	float CooldownNumberMinDuration = 1.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CooldownMaterial;

    UPROPERTY(EditDefaultsOnly, Category="UI")
    bool bShowFullName = false;

	FName RequestId;
	bool bHovered = false;
	bool bSelected = false;
	float SampledCooldownRemaining = 0;
	float SampledCooldownDuration = 0;
	double CooldownSampledAt = 0;
	int32 DisplayedCooldownTenths = INDEX_NONE;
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
	virtual void NativeDestruct() override;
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

	/** 강화 단계 테두리와 독립된 연결 강조는 I 화면과 같은 표시 연결자를 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category="UI|Circle Focus")
	TMap<FName, FName> CircleFocusWidgets;

	UPROPERTY(Transient)
	TObjectPtr<UWCircleFocusPresenter> CircleFocus;
};
