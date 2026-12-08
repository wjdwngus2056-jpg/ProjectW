// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "WMissionBoardWidget.generated.h"

class UButton;
class UPanelWidget;
class UTextBlock;
struct FWStationMissionOffer;

DECLARE_MULTICAST_DELEGATE_OneParam(FWMissionBoardSelection, FName);

/** Designer에서 만든 미션 항목의 표시 값과 클릭 요청만 연결한다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWMissionBoardEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyOffer(const FWStationMissionOffer& Offer, bool bSelected);
	FWMissionBoardSelection OnMissionChosen;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleChoose();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ChooseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MissionName;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectedIndicator;

	FName MissionId;
};

/** 에디터에 지정한 항목 위젯에 제안 목록을 표시하는 게시판 화면이다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWMissionBoardWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void ApplyOffers(const TArray<FWStationMissionOffer>& Offers, FName SelectedMissionId);
	void ShowSelectionRejected();
	FWMissionBoardSelection OnMissionChosen;

protected:
	virtual void NativeOnInitialized() override;

private:
	void ForwardChoice(FName MissionId);

	UPROPERTY(EditDefaultsOnly, Category = "Mission Board")
	TSubclassOf<UWMissionBoardEntryWidget> EntryClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> MissionList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMessage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RejectedMessage;
};
