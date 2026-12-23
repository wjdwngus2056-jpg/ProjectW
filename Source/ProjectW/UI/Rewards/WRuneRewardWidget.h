// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "WRuneRewardWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UPanelWidget;
class UWThemeImage;

/** 선택 화면에 필요한 표시 복사본. 게임 객체·정의 포인터·추첨 상태를 전달하지 않는다. */
struct FWRuneRewardCardView
{
	FName RuneId;
	FText Name, Rarity, Description, Conditions, Effects, CompatibleSkills;
	TSoftObjectPtr<UTexture2D> Icon;
	/** 후보를 선택했을 때의 표시 단계다. 현재 HUD 상태를 변경하지 않는다. */
	uint8 EnhancementStage = 0;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FWRuneChosen, FName);

/** Designer 카드에 값과 클릭만 연결한다. 레이아웃·정적 문구·스타일은 WBP가 소유한다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWRuneRewardCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyCard(const FWRuneRewardCardView& View);
	FWRuneChosen OnChosen;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void Choose();

	UFUNCTION()
	void Hovered();

	UFUNCTION()
	void Unhovered();

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> ChooseButton;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> RuneIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWThemeImage> EnhancementFrame;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> HoverFrame;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> RuneName;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> RarityText;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> ConditionsText;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> EffectsText;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> CompatibleSkillsText;

	FName RuneId;
};

/** 동적 목록은 에디터에서 지정한 카드 WBP로만 생성한다. 실패 표시도 Designer 위젯이다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWRuneRewardWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void ApplyCards(const TArray<FWRuneRewardCardView>& Cards);
	void ShowInventoryFull();
	FWRuneChosen OnChosen;

protected:
	virtual void NativeOnInitialized() override;

private:
	void Choose(FName RuneId);

	UPROPERTY(EditDefaultsOnly, Category="Reward")
	TSubclassOf<UWRuneRewardCardWidget> CardClass;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UPanelWidget> CandidateList;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> CloseButton;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UWidget> InventoryFullMessage;
};
