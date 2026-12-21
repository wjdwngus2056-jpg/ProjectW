// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WPlayerCameraArmComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "ProjectW/Actors/Buildings/WRoofOcclusionSubsystem.h"

FVector UWPlayerCameraArmComponent::BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation,
	bool bHitSomething, float DeltaTime)
{
	if (!bHitSomething)
	{
		return DesiredArmLocation;
	}
	UWorld* World = GetWorld();
	const auto* Occlusion = World ? World->GetSubsystem<UWRoofOcclusionSubsystem>() : nullptr;
	if (!Occlusion)
	{
		return Super::BlendLocations(DesiredArmLocation, TraceHitLocation, bHitSomething, DeltaTime);
	}

	// 기본 카메라 채널의 충돌은 유지하면서, 화면 가림을 처리할 수 있는 메시만 건너뛴다.
	const FVector Start = GetComponentLocation() + TargetOffset;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(ProbeSize);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerCameraObstruction), false, GetOwner());
	FHitResult Hit;
	while (World->SweepSingleByChannel(Hit, Start, DesiredArmLocation, FQuat::Identity, ProbeChannel, Shape, Params))
	{
		if (!Occlusion->CanOccludeCamera(Hit.GetComponent()))
		{
			return Hit.Location;
		}
		Params.AddIgnoredComponent(Hit.GetComponent());
	}
	return DesiredArmLocation;
}
