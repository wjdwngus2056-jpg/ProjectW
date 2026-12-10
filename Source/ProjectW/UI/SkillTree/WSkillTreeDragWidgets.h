// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/UserWidget.h"
#include "WSkillTreeViewTypes.h"
#include "WCircleMenuWidget.h"
#include "WSkillTreeDragWidgets.generated.h"

class UBorder;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE_OneParam(FWSkillCardSelected, FName);
DECLARE_MULTICAST_DELEGATE_TwoParams(FWSkillTreeEquipRequest, const FWLearnedSkillDrag&, EWAbilitySlot);

/** 시각적 끌기에는 소유자·진행 세대·노드 ID만 담는다. 습득/장착 상태는 이동하지 않는다. */
UCLASS()
class PROJECTW_API UWSkillDragOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly)
	FWLearnedSkillDrag Request;

	// 드롭 강조 표시 전용 힌트다. 실제 슬롯 호환성은 도메인이 정의에서 다시 검사한다.
	UPROPERTY(BlueprintReadOnly)
	EWAbilitySlot PreviewSlot = EWAbilitySlot::BasicAttack;

	UPROPERTY(BlueprintReadOnly)
	TArray<FName> EligibleTargets;
};

/** 클릭은 상세 선택, 습득한 액티브의 끌기는 장착 요청을 준비한다. 취소에는 상태 변경이 없다. */
UCLASS()
class PROJECTW_API UWSkillTreeNodeCard : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplySnapshot(const FWSkillTreeNodeView& Value);
	FWSkillCardSelected OnSelected;
	FWLoadoutDragStarted OnDragStarted;

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event, UDragDropOperation*& Operation) override;

private:
	FWSkillTreeNodeView Snapshot;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TagLabel;
};

/** 기본/특수 슬롯은 대상 슬롯만 붙여 요청한다. 잘못된 드롭도 최종 판정·사유는 도메인에서 받는다. */
UCLASS(Blueprintable)
class PROJECTW_API UWSkillTreeEquipSlot : public UUserWidget
{
	GENERATED_BODY()

public:
	void ApplySnapshot(const FWSkillTreeSlotView& Value);
	FWSkillTreeEquipRequest OnEquipRequested;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnDragEnter(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& Event, UDragDropOperation* Operation) override;
	virtual bool NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;

private:
	FWSkillTreeSlotView Snapshot;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;
};
