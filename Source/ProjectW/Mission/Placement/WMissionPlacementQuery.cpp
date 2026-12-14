// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionPlacementQuery.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"

bool WMissionPlacement::ProjectStandingPoint(const ACharacter& Player, const FVector& Desired, FVector& Floor, FVector& Center)
{
	const auto* Capsule = Player.GetCapsuleComponent();
	const auto* Movement = Player.GetCharacterMovement();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Player.GetWorld());
	FNavLocation Projected;
	if (!Capsule || !Movement || !Nav || Desired.ContainsNaN() ||
		!Nav->ProjectPointToNavigation(Desired, Projected, FVector(45, 45, 150), &Movement->GetNavAgentPropertiesRef()) ||
		FVector::DistSquared2D(Desired, Projected.Location) > FMath::Square(45.0))
		return false;

	// NavMesh의 높이는 실제 발밑 충돌면과 다를 수 있다. 짧은 하향 검사로 지붕/잘못된 단차를 배제한다.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionStandingPoint), false, &Player);
	FHitResult Ground;
	if (!Player.GetWorld()->LineTraceSingleByChannel(Ground, Projected.Location + FVector(0, 0, 80),
		Projected.Location - FVector(0, 0, 100), Capsule->GetCollisionObjectType(), Query) ||
		Ground.ImpactNormal.Z < Movement->GetWalkableFloorZ() ||
		FMath::Abs(Ground.ImpactPoint.Z - Desired.Z) > Movement->MaxStepHeight)
		return false;

	Floor = Ground.ImpactPoint;
	Center = Floor + FVector(0, 0, Capsule->GetScaledCapsuleHalfHeight() + 2.5f);
	return !Player.GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()), Query,
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool WMissionPlacement::CompletePath(const AActor& Context, const FVector& From, const FVector& To, float* Length, TArray<FVector>* Points)
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Context.GetWorld());
	FNavLocation Start, End;
	if (!Nav || !Nav->ProjectPointToNavigation(From, Start, FVector(45, 45, 150)) ||
		!Nav->ProjectPointToNavigation(To, End, FVector(45, 45, 150)))
		return false;
	// Actor 높이가 달라도 같은 보행점이면 도착한 상태다. 다른 점에는 완전 경로만 허용한다.
	if (Start.Location.Equals(End.Location, 1.0))
	{
		if (Length)
			*Length = 0;
		if (Points)
			*Points = {Start.Location, End.Location};
		return true;
	}
	const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Context.GetWorld(), Start.Location, End.Location, const_cast<AActor*>(&Context));
	if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.IsEmpty() ||
		FVector::DistSquared2D(Path->PathPoints.Last(), End.Location) > FMath::Square(45.0))
		return false;
	if (Length)
		*Length = Path->GetPathLength();
	if (Points)
		*Points = Path->PathPoints;
	return true;
}
