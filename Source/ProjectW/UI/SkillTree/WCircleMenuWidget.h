// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "ProjectW/AbilitySystem/Progression/WSkillEquipRequest.h"
#include "Blueprint/DragDropOperation.h"
#include "ProjectW/UI/Loadout/WCircleFocusPresenter.h"
#include "WCircleMenuWidget.generated.h"

class UCanvasPanel;
class UTextBlock;
class UBorder;
class UImage;
class UWThemeImage;
class UDragDropOperation;
class APlayerController;
DECLARE_MULTICAST_DELEGATE_OneParam(FWLoadoutDragStarted, UDragDropOperation*);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FWCirclePlaceRequested, const FWLearnedSkillDrag&, FName, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FWCircleRuneMove, const FWItemMoveRequest&);

/** 현재 써클의 끌기는 안정 ID 요청과 표시용 드롭 후보만 전달한다. 장착 상태는 이동하지 않는다. */
UCLASS()
class PROJECTW_API UWSkillDragOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly)
	FWLearnedSkillDrag Request;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;
};

/** 왼쪽 공통 서클·단축바의 값 계약. 입력 키는 서클 표시값에 포함하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWCircleSkillView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName TargetId;

	UPROPERTY(BlueprintReadOnly)
	FName CircleId;

	UPROPERTY(BlueprintReadOnly)
	FText Label;

	UPROPERTY(BlueprintReadOnly)
	FText Name;

	UPROPERTY(BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	/** HUD/K와 같은 현재 미션 상태에서 읽는 표시 단계다. */
	UPROPERTY(BlueprintReadOnly)
	uint8 EnhancementStage = 0;

	UPROPERTY(BlueprintReadOnly)
	FName AbilityId;

	UPROPERTY(BlueprintReadOnly)
	FText TagText;

	UPROPERTY(BlueprintReadOnly)
	FText Tooltip;

	UPROPERTY(BlueprintReadOnly)
	FWLearnedSkillDrag Drag;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;

	UPROPERTY(BlueprintReadOnly)
	bool bAvailable = false;

	UPROPERTY(BlueprintReadOnly)
	bool bHotbar = false;

	UPROPERTY(BlueprintReadOnly)
	FKey Key;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWCircleLoadoutView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FWInventoryView Inventory;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWCircleSkillView> Skills;

	UPROPERTY(BlueprintReadOnly)
	TArray<FWCircleSkillView> Hotbar;
};

/** 브리지만 도메인을 조회해 공통 값 계약을 만든다. 위젯에서 호출하지 않는다. */
PROJECTW_API FWCircleLoadoutView WBuildCircleLoadoutView(APlayerController* Controller);
PROJECTW_API TArray<FName> WSkillDropTargets(APlayerController* Controller, const FWLearnedSkillDrag& Drag);

/** Designer 술법 슬롯은 표시 사본을 적용하고 안정 ID 요청만 전달한다. */
UCLASS()
class PROJECTW_API UWCircleSkillSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Apply(const FWCircleSkillView& Value, bool bEditable);
	void SetDropHighlight(bool bEligible);
	void SetCircleFocused(bool bFocused);
	FWCircleFocusChanged OnCircleFocusChanged;
	FWCirclePlaceRequested OnPlaceRequested;
	FWLoadoutDragStarted OnDragStarted;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& Event) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation) override;
	virtual bool NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;

private:
	FWCircleSkillView Snapshot;
	bool bInteractive = false;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UBorder> Frame;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> TagLabel;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UImage> SkillIcon;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWThemeImage> EnhancementFrame;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> DropHighlight;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UWidget> CircleHighlight;
};

/** Designer 써클의 표시 사본·드래그 강조와 요청 연결을 관리한다. */
UCLASS(Abstract)
class PROJECTW_API UWCircleMenuWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void ApplyLoadout(const FWCircleLoadoutView& Value, bool bSkillMode);
	void BeginHighlight(UDragDropOperation* Operation);
	void RegisterTarget(FName Id, UWidget* Widget, const FText& Label);
	FWCirclePlaceRequested OnPlaceRequested;
	FWCircleRuneMove OnRuneMove;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	void RegisterItemSlot(class UWItemSlotWidget* Widget, const FWItemSlotView& Value);
	/** 보관칸·써클 소켓·드래그가 같은 Designer 항목 클래스를 쓴다. */
	class UWItemSlotWidget* CreateItemSlot(bool bSocket = false);

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<class UWItemSlotWidget> ItemSlotClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<class UWItemSlotWidget> RuneSocketClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UWCircleSkillSlotWidget> CircleSkillSlotClass;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RightPanel;

	/** 안정 써클 ID와 Designer의 강조 위젯 이름을 연결한다. */
	UPROPERTY(EditDefaultsOnly, Category="UI|Circle Focus")
	TMap<FName, FName> CircleFocusWidgets;

	UPROPERTY(Transient)
	TObjectPtr<UWCircleFocusPresenter> CircleFocus;

private:
	UFUNCTION()
	void EndHighlight(UDragDropOperation* Operation);

	UFUNCTION()
	void ForwardMove(const FWItemMoveRequest& Request);
	void ApplyDesignerCircles(const FWCircleLoadoutView& Value, bool bSkillMode);

	struct FTarget { TWeakObjectPtr<UWidget> Widget; FText Label; };
	TMap<FName, FTarget> Targets;

	UPROPERTY(Transient)
	TObjectPtr<UDragDropOperation> ActiveDrag;
};
