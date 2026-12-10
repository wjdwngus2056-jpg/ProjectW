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

	UPROPERTY(BlueprintAssignable, Category="UI")
	FWItemMoveRequested OnMoveRequested;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWItemSlotView& Value);

	virtual void NativeOnInitialized() override;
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

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> EmptyLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> LockedLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> TagLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> EffectStateLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> ActiveMark;
};

/** 반지름은 표시만 담당한다. 써클 판정은 안정적인 ID와 도메인 관계를 사용한다. */
UCLASS()
class PROJECTW_API UWCircleDiagram : public UUserWidget
{
	GENERATED_BODY()

public:
	int32 CircleCount = 0;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};

/** 테스트용 임시 UI: 심장·동심원 써클과 보관칸의 실제 드래그 경로를 검증한다. BP로 표현을 교체한다. */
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
	void AddSlot(const FWItemSlotView& Value, FVector2D Position, FVector2D Size);
	bool bNativeLayout = false;
};
