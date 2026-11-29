// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WFireStateComponent.generated.h"

/** 화재 한 개의 누적 강도만 소유한다. 입력·표현·미션 집계는 호출자의 책임이다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFireStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireStateComponent();

	/** 검증된 도구의 진압량을 누적한다. 재발화·자동 회복은 이번 범위에 없다. */
	float ApplySuppression(float Amount);

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsExtinguished() const { return Intensity <= 0; }

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float MaximumIntensity = 100;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Fire")
	float Intensity = 100;
};
