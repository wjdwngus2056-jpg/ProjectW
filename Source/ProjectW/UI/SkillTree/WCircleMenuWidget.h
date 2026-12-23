// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "ProjectW/UI/Screens/WMenuWidget.h"
#include "ProjectW/Items/Inventory/WInventoryTypes.h"
#include "ProjectW/AbilitySystem/Progression/WSkillEquipRequest.h"
#include "Components/InputKeySelector.h"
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
DECLARE_MULTICAST_DELEGATE_TwoParams(FWHotbarKeyRequested, FName, FKey);
DECLARE_MULTICAST_DELEGATE_OneParam(FWCircleRuneMove, const FWItemMoveRequest&);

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

/** 테스트용 슬롯. 실제 장착 규칙을 구현하지 않고 안정 ID 요청만 전달한다. */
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

UCLASS()
class PROJECTW_API UWHotbarKeySelector : public UInputKeySelector
{
	GENERATED_BODY()

public:
	void InitializeKey(FName Slot, FKey Key);
	FWHotbarKeyRequested OnRequested;

private:
	UFUNCTION()
	void HandleKey(FInputChord Chord);

	FName SlotId;
};

/** I/K 공통 테스트용 임시 틀. 왼쪽 서클·단축바와 드래그 조명만 소유한다. */
UCLASS(Abstract)
class PROJECTW_API UWCircleMenuWidget : public UWMenuWidget
{
	GENERATED_BODY()

public:
	void ApplyLoadout(const FWCircleLoadoutView& Value, bool bSkillMode);
	void BeginHighlight(UDragDropOperation* Operation);
	void RegisterTarget(FName Id, UWidget* Widget, const FText& Label);
	FWCirclePlaceRequested OnPlaceRequested;
	FWHotbarKeyRequested OnKeyRequested;
	FWCircleRuneMove OnRuneMove;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	void SetHeader(const FString& Title);
	void RegisterItemSlot(class UWItemSlotWidget* Widget, const FWItemSlotView& Value);
	/** 보관칸·써클 소켓·드래그가 같은 Designer 항목 클래스를 쓴다. */
	class UWItemSlotWidget* CreateItemSlot(bool bSocket = false);

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<class UWItemSlotWidget> ItemSlotClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<class UWItemSlotWidget> RuneSocketClass;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UWCircleSkillSlotWidget> CircleSkillSlotClass;

	/** 선의 색·두께·광륜은 저장된 Designer 템플릿이 정한다. */
	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<class UWRuneLinkWidget> RuneLinkClass;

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
	TObjectPtr<UCanvasPanel> Layout;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> CirclePanel;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> BarPanel;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Highlight;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Header;

	UPROPERTY(Transient)
	TObjectPtr<UDragDropOperation> ActiveDrag;
};
