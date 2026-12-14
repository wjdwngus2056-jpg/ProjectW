// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"

class ACharacter;

/** 최신 보행면·실제 이동 캡슐·완전 경로를 함께 확인한다. 월드/시도 상태를 보유하지 않는다. */
namespace WMissionPlacement
{
	bool ProjectStandingPoint(const ACharacter& Player, const FVector& Desired, FVector& Floor, FVector& Center);
	bool CompletePath(const AActor& Context, const FVector& From, const FVector& To, float* Length = nullptr, TArray<FVector>* Points = nullptr);
}
