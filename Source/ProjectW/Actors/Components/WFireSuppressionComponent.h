// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WFireSuppressionComponent.generated.h"

class AWFireSource;

/** 현재 캐릭터의 고정 도구 요청·조준·진압 판정 소유자. 전투 슬롯·임시 표현과 분리한다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFireSuppressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireSuppressionComponent();

	/** 입력은 의도만 전달한다. 매 틱 현재 생존·사거리·시야·목표를 다시 검증한다. */
	void BeginUse(const FVector& Direction);
	void UpdateAim(const FVector& Direction);
	void StopUse();

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsApplying() const { return CurrentTarget.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Fire")
	AWFireSource* GetCurrentTarget() const;

	FVector GetTraceStart() const;
	FVector GetTraceEnd() const { return TraceEnd; }
	bool IsUseRequested() const { return bUseRequested; }

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float Range = 650;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.1"))
	float SuppressionPerSecond = 25;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool CanUse() const;

	TWeakObjectPtr<AWFireSource> CurrentTarget;
	FVector AimDirection = FVector::ZeroVector;
	FVector TraceEnd = FVector::ZeroVector;
	bool bUseRequested = false;
};
