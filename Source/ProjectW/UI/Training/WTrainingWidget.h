// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "ProjectW/FireStation/Training/WTrainingDefinition.h"
#include "WTrainingWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

/** 표시 스냅샷은 값만 담는다. 위젯은 플레이어·NPC·저장 규칙을 조회하지 않는다. */
struct PROJECTW_API FWTrainingNodeView
{
	FWTrainingRequest Request;
	FText Name;
	FText Description;
	FText CostAndPrerequisites;
	FText Effects;
	FText Status;
	bool bCanTrain = false;
};

struct PROJECTW_API FWTrainingView
{
	FText Name;
	FText Description;
	FText Balance;
	FText CurrentBenefits;
	TArray<FWTrainingNodeView> Nodes;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FWTrainRequested, const FWTrainingRequest&);

/** Designer 항목의 버튼은 받은 요청 값을 그대로 연결자에게 보낸다. */
UCLASS(Blueprintable)
class PROJECTW_API UWTrainingNodeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWTrainingNodeView& View);
	FWTrainRequested OnTrainRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION()
	void Train();

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> TrainButton;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> NodeName;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Description;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> CostAndPrerequisites;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Effects;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Status;

private:
	FWTrainingRequest Request;
};

/** 테스트용 임시 훈련 메뉴. 배치와 고정 문구는 저장 Designer가 소유한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWTrainingWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWTrainingView& View);
	void ShowResult(const FText& Message);
	FWTrainRequested OnTrainRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION()
	void Close();

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UWTrainingNodeWidget> NodeClass;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UVerticalBox> NodeList;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> NpcName;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> NpcDescription;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Balance;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> CurrentBenefits;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> RequestStatus;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UButton> CloseButton;
};
