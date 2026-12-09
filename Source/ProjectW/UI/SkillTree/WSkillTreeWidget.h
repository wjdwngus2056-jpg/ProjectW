// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "WCircleMenuWidget.h"
#include "WSkillTreeViewTypes.h"
#include "WSkillTreeDragWidgets.h"
#include "WSkillTreeWidget.generated.h"

class UCanvasPanel;
class UTextBlock;
class UVerticalBox;

DECLARE_MULTICAST_DELEGATE_OneParam(FWSkillTreeNodeRequest, FName);

/** Designer 버튼은 안정 ID 요청만 전달한다. 장착·구매 판정은 소유하지 않는다. */
UCLASS()
class PROJECTW_API UWSkillTreeChoiceButton : public UButton
{
	GENERATED_BODY()

public:
	void InitializeChoice(FName Id);
	FWSkillTreeNodeRequest OnChoice;

private:
	UFUNCTION()
	void HandleClick();

	FName ChoiceId;
};

/** 선행 연결선과 노드 카드를 표시하는 교체 가능한 테스트용 임시 UI다. */
UCLASS()
class PROJECTW_API UWSkillTreeGraphWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplyNodes(const TArray<FWSkillTreeNodeView>& Nodes, EWSkillTreeBranch Branch);
	FWSkillTreeNodeRequest OnNodeSelected;
	FWLoadoutDragStarted OnDragStarted;

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** 반복 카드는 Designer 템플릿을 사용하며 배치는 노드 정의에서 전달받는다. */
	UPROPERTY(EditDefaultsOnly, Category="SkillTree")
	TSubclassOf<UWSkillTreeNodeCard> NodeCardClass;

	UPROPERTY(EditDefaultsOnly, Category="SkillTree")
	FVector2D NodeSize = FVector2D(220, 96);

private:
	TArray<FWSkillTreeNodeView> VisibleNodes;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Canvas;
};

/** 값 스냅샷·ID 요청 전용 UMG 계약. 공용 메뉴의 생성·포커스 정책은 외부에서 연결한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWSkillTreeWidget : public UWCircleMenuWidget
{
	GENERATED_BODY()

public:
	void ApplySnapshot(const FWSkillTreeView& Value);
	FWSkillTreeNodeRequest OnPurchaseRequested;
	FWSkillTreeEquipRequest OnEquipRequested;

	UFUNCTION(BlueprintCallable, Category="SkillTree")
	void RequestPurchase(FName NodeId);

	UFUNCTION(BlueprintCallable, Category="SkillTree")
	void RequestEquip(const FWLearnedSkillDrag& Request, EWAbilitySlot TargetSlot);

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	UFUNCTION(BlueprintImplementableEvent, Category="SkillTree")
	void OnSnapshotChanged(const FWSkillTreeView& Value);

	UPROPERTY(BlueprintReadOnly, Category="SkillTree")
	FWSkillTreeView Snapshot;

private:
	void SelectBranch(FName BranchId);
	void SelectNode(FName NodeId);
	void HandleAction(FName Action);
	void RefreshDisplay();
	FName SelectedNode;
	EWSkillTreeBranch SelectedBranch = EWSkillTreeBranch::Firefighting;

	UPROPERTY(Transient, meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> CurrencyText;

	UPROPERTY(Transient, meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient, meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(Transient)
	TObjectPtr<UWSkillTreeGraphWidget> Graph;

	UPROPERTY(Transient, meta=(BindWidgetOptional))
	TObjectPtr<UWSkillTreeChoiceButton> PurchaseButton;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWSkillTreeEquipSlot>> EquipSlots;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWSkillTreeChoiceButton>> BranchButtons;
};
