// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireStateComponent.h"

UWFireStateComponent::UWFireStateComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWFireStateComponent::BeginPlay()
{
	Super::BeginPlay();
	// 강도는 월드별 실행 상태다. 재출동은 정의값에서 새로 시작한다.
	MaximumIntensity = FMath::IsFinite(MaximumIntensity) ? FMath::Max(1.0f, MaximumIntensity) : 100;
	Intensity = MaximumIntensity;
}

float UWFireStateComponent::ApplySuppression(float Amount)
{
	if (!FMath::IsFinite(Amount) || Amount <= 0 || IsExtinguished())
		return 0;

	const float Applied = FMath::Min(Intensity, Amount);
	Intensity -= Applied;
	return Applied;
}
