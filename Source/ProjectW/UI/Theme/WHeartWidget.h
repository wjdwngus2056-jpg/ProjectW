// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WHeartWidget.generated.h"

class UButton;
class UImage;
class UMaterialInstanceDynamic;

DECLARE_MULTICAST_DELEGATE(FWHeartClicked);

/** Designer의 고정 버튼과 심장 UI 머티리얼을 연결한다. 게임 상태와 메뉴 판정은 소유하지 않는다. */
UCLASS(Abstract, Blueprintable)
class PROJECTW_API UWHeartWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	FWHeartClicked OnClicked;
	/** 도메인에서 강화가 확정된 경우에만 일회 반응을 더한다. 기본 루프는 되감지 않는다. */
	void PlayUpgradeResponse();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, Category = "Heart|Motion", meta = (ClampMin = "0.25", ClampMax = "1.8"))
	float MotionStrength = 1.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Heart|Motion", meta = (ClampMin = "0.4", ClampMax = "1.8"))
	float FlowSpeed = 1.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Heart|Motion", meta = (ClampMin = "0.0"))
	float HoverBrightness = 1.8f;

private:
	UFUNCTION()
	void Hovered();

	UFUNCTION()
	void Unhovered();

	UFUNCTION()
	void Clicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> HeartImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> HeartButton;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeartMaterial;

	float HoverAmount = 0;
	float UpgradeElapsed = -1;
	bool bHovered = false;
};
