// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "GameFramework/SpringArmComponent.h"
#include "WPlayerCameraArmComponent.generated.h"

/** 공용 가림이 처리하는 환경 메시를 만날 때 플레이어의 카메라 거리를 유지한다. */
UCLASS()
class PROJECTW_API UWPlayerCameraArmComponent : public USpringArmComponent
{
	GENERATED_BODY()

protected:
	virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation,
		bool bHitSomething, float DeltaTime) override;
};
