// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WMissionViewTypes.h"
#include "WMissionHUDWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UHorizontalBox;
class UWBasicSkillSlotWidget;
class UWHeartWidget;
class UImage;
class UButton;
class UMaterialInstanceDynamic;

DECLARE_MULTICAST_DELEGATE(FWHUDMenuRequested);

/** 값 스냅샷만 표시하는 UMG 계약. BP 자식으로 배치·표현을 교체할 수 있다. */
UCLASS(Blueprintable)
class PROJECTW_API UWMissionHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 연결 코드가 생성 직후와 값 변경 때 호출한다. 위젯은 원본 상태를 조회하지 않는다. */
	void ApplySnapshot(const FWMissionHUDView& Value);

	/** 메뉴 진입은 연결자에게 요청하며 HUD는 장착이나 입력 잠금을 판정하지 않는다. */
	FWHUDMenuRequested OnLoadoutRequested;
	FWHUDMenuRequested OnInventoryRequested;
	void PlayUpgradeResponse();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

	/** 지연 잔상은 표시 상태만 보간한다. 실제 체력 채움은 스냅샷 즉시 반영한다. */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Vitals", meta = (ClampMin = "0.0"))
	float DamageTrailDelay = 0.18f;

	UPROPERTY(EditDefaultsOnly, Category = "UI|Vitals", meta = (ClampMin = "0.01"))
	float DamageTrailDuration = 0.45f;

	UFUNCTION()
	void RequestInventory();

	UFUNCTION(BlueprintImplementableEvent, Category="UI")
	void OnSnapshotChanged(const FWMissionHUDView& Value);

	UPROPERTY(BlueprintReadOnly, Category="UI")
	FWMissionHUDView Snapshot;

	/** 구형 표시 에셋 직렬화 호환용. 새로운 화면은 Designer 배치만 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category="UI")
	bool bCompactLayout = false;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> ObjectiveText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> GuidanceText;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> InteractionText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> HotbarText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UTextBlock> StationText;

    UPROPERTY(meta=(BindWidgetOptional))
    TObjectPtr<UHorizontalBox> HotbarPanel;

    UPROPERTY(EditDefaultsOnly, Category="UI")
    TSubclassOf<UWBasicSkillSlotWidget> HotbarSlotClass;

	/** 십자형 슬롯의 ID와 위젯 이름은 Designer 기본값에서 연결한다. */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TMap<FName, FName> HUDSlotNames;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWHeartWidget> Heart;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> InventoryButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> VitalsImage;

private:
	void ApplyVitals(const FWMissionHUDView& Value);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VitalsMaterial;

	bool bHasVitalsSample = false;
	float HealthFill = 0;
	float HealthTrail = 0;
	float TrailFrom = 0;
	float TrailHoldRemaining = 0;
	float TrailElapsed = 0;
};
