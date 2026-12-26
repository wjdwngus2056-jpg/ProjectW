// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/DragDropOperation.h"
#include "ProjectW/UI/SkillTree/WCircleMenuWidget.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "WInventoryWidget.generated.h"

class UBorder;
class UTextBlock;
class UCanvasPanel;
class UImage;
class UUniformGridPanel;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWItemMoveRequested, const FWItemMoveRequest&, Request);

/** 어떤 장착 아이템에도 같은 payload를 쓴다. 위젯/Actor 참조를 게임플레이 권한으로 전달하지 않는다. */
UCLASS()
class PROJECTW_API UWItemDragOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly)
	FWItemMoveRequest Request;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;
};

/** 슬롯은 값만 표시하며 드롭 대상 ID를 붙여 요청한다. 보유·호환성 판정은 하지 않는다. */
UCLASS(Blueprintable)
class PROJECTW_API UWItemSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="UI")
	void ApplySnapshot(const FWItemSlotView& Value);
	FWLoadoutDragStarted OnDragStarted;
	bool bInteractive = true;
	void SetDropHighlight(bool bEligible);
	/** 연결 강조는 효과 상태·드롭 가능 표시와 별도 레이어다. */
	void SetCircleFocused(bool bFocused);
	FWCircleFocusChanged OnCircleFocusChanged;

	UPROPERTY(BlueprintAssignable, Category="UI")
	FWItemMoveRequested OnMoveRequested;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWItemSlotView& Value);

	virtual void NativeOnInitialized() override;
	virtual void NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& Event) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation) override;
	virtual bool NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;

	UPROPERTY(BlueprintReadOnly)
	FWItemSlotView Snapshot;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UBorder> Frame;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	// Designer의 표시 연결점이다. 정적 문구·레이아웃은 WBP_ItemSlot이 소유한다.
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ItemName;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> RarityLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> ItemIcon;

	/** 빈 홈과 장착된 강화석의 대비는 Designer가 정하고 스냅샷의 점유 여부만 연결한다. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> EmptySurface;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> OccupiedSurface;

	/** 새 소켓은 고정 배경과 드롭 강조를 독립 레이어로 유지한다. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> DropHighlight;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> EmptyLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> LockedLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> TagLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> EffectStateLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> ActiveMark;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> InactiveMark;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> CircleHighlight;
};

/** 반지름은 표시만 담당한다. 써클 판정은 안정적인 ID와 도메인 관계를 사용한다. */
UCLASS()
class PROJECTW_API UWCircleDiagram : public UUserWidget
{
	GENERATED_BODY()

public:
	int32 CircleCount = 0;


};

/** Designer의 써클·보관칸에 표시 값과 이동 요청만 연결한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWInventoryWidget : public UWCircleMenuWidget
{
	GENERATED_BODY()

public:
	void ApplySnapshot(const FWInventoryView& Value);
	void ShowRequestResult(const FText& Reason);
	class UWRuneCraftingPanelWidget* GetCraftingPanel() const { return CraftingPanel; }

	/** 디자이너 배치에서도 같은 요청 경로로 전달한다. */
	UFUNCTION(BlueprintCallable, Category="UI")
	void RequestMove(const FWItemMoveRequest& Request);

	UPROPERTY(BlueprintAssignable, Category="UI")
	FWItemMoveRequested OnMoveRequested;

protected:
	virtual void NativeOnInitialized() override;

	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWInventoryView& Value);

	UPROPERTY(BlueprintReadOnly, Category="UI")
	FWInventoryView Snapshot;

	/** 디자이너 배치는 자식 슬롯에 같은 값·요청 연결을 구현하면 된다. */
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UCanvasPanel> SlotCanvas;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<class UWRuneCraftingPanelWidget> CraftingPanel;

private:
    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UUniformGridPanel> ItemGrid;

    UPROPERTY(EditDefaultsOnly, Category="UI", meta=(ClampMin="1"))
    int32 InventoryColumns = 4;

    /** 동적 보관칸의 정렬도 Designer 기본값에서 편집한다. */
    UPROPERTY(EditDefaultsOnly, Category="UI")
    TEnumAsByte<EHorizontalAlignment> ItemHorizontalAlignment = HAlign_Center;

    UPROPERTY(EditDefaultsOnly, Category="UI")
    TEnumAsByte<EVerticalAlignment> ItemVerticalAlignment = VAlign_Center;
};
