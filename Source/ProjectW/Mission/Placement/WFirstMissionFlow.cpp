// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirstMissionLayoutRules.h"
#include "WFirstMissionLayoutPlan.h"
#include "WMissionPlacementQuery.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"

namespace
{
	bool ClearOfEncounters(const FVector& Point, const TArray<TObjectPtr<AActor>>& Encounters, float Clearance,
		const AActor* Context = nullptr)
	{
		return !Encounters.ContainsByPredicate([&](const auto& Actor)
		{
			if (!IsValid(Actor) || FVector::DistSquared2D(Point, Actor->GetActorLocation()) >= FMath::Square(Clearance))
				return false;
			if (!Context)
				return true;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionFlowCover), false, Context);
			Query.AddIgnoredActor(Actor);
			return !Context->GetWorld()->LineTraceTestByChannel(Point + FVector(0, 0, 90), Actor->GetActorLocation(), ECC_Visibility, Query);
		});
	}

	bool PassesEncounter(const TArray<FVector>& Route, const AActor& Encounter, const AActor& Context)
	{
		FVector Point = Encounter.GetActorLocation();
		Point.Z = 0;
		for (int32 I = 1; I < Route.Num(); ++I)
		{
			FVector A = Route[I - 1], B = Route[I];
			A.Z = B.Z = 0;
			const FVector Closest = FMath::ClosestPointOnSegment(Point, A, B);
			if (FVector::DistSquared2D(Point, Closest) <= FMath::Square(550.f))
			{
				FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionFlowEncounter), false, &Context);
				Query.AddIgnoredActor(&Encounter);
				if (!Context.GetWorld()->LineTraceTestByChannel(Closest + FVector(0, 0, 90), Encounter.GetActorLocation(), ECC_Visibility, Query))
					return true;
			}
		}
		return false;
	}
}

bool AWFirstMissionLayoutRules::IsOutsideBoundary(const FVector& Point, float Radius) const
{
	if (!bPlanReady || Perimeter.Num() < 3 || IsInsideMissionPerimeter(Point, Perimeter))
		return false;
	FVector Flat = Point;
	Flat.Z = 0;
	for (int32 I = 0; I < Perimeter.Num(); ++I)
	{
		if (FMath::PointDistToSegment(Flat, Perimeter[I], Perimeter[(I + 1) % Perimeter.Num()]) < Radius + 5)
			return false;
	}
	return true;
}

bool AWFirstMissionLayoutRules::ResolveArrival(const ACharacter& Player, const FVector& OriginalEntry, FTransform& Out) const
{
	const FVector Inward = OuterGateInward.GetSafeNormal2D();
	if (!bPlanReady || !bUseEntranceArrival || Inward.IsNearlyZero() ||
		!FMath::IsFinite(ArrivalStandOff) || ArrivalStandOff < 200)
		return false;
	const FVector Across(-Inward.Y, Inward.X, 0);
	const float Radius = Player.GetCapsuleComponent()->GetScaledCapsuleRadius();
	// 가장 외곽 대문 하나를 기준으로 고른다. 개별 건물 문·적 거리·후속 보상 후보를 조회하지 않는다.
	for (float Distance : {ArrivalStandOff, FMath::Max(200.f, ArrivalStandOff - 100), ArrivalStandOff + 100, ArrivalStandOff + 200})
	{
		for (float Side : {0.f, -100.f, 100.f, -150.f, 150.f})
		{
			const FVector Desired = OuterGateCenter - Inward * Distance + Across * Side;
			FVector Floor, Center;
			float GateTravel = 0;
			if (!WMissionPlacement::ProjectStandingPoint(Player, Desired, Floor, Center) ||
				!IsOutsideBoundary(Floor, Radius) || FVector::DotProduct(Floor - OuterGateCenter, Inward) > -200 ||
				!WMissionPlacement::CompletePath(Player, OriginalEntry, Floor) ||
				!WMissionPlacement::CompletePath(Player, Floor, OuterGateCenter, &GateTravel) ||
				GateTravel > FVector::Dist2D(Floor, OuterGateCenter) + 100)
				continue;
			Out = FTransform((OuterGateCenter - Floor).GetSafeNormal2D().Rotation(), Center);
			return true;
		}
	}
	return false;
}

bool AWFirstMissionLayoutRules::ResolveFlowAnchor(FName Id, const ACharacter& Player, const FTransform& Arrival, FVector& Out) const
{
	const auto* Definition = FlowAnchors.FindByPredicate([Id](const auto& Anchor) { return Anchor.AnchorId == Id; });
	if (!bPlanReady || !Definition || Id.IsNone() || Definition->YardOffset.ContainsNaN() ||
		!FMath::IsFinite(Definition->SearchRadius) || Definition->SearchRadius < 0 || Definition->SearchRadius > 3000 ||
		!FMath::IsFinite(Definition->EncounterClearance) || Definition->EncounterClearance < 0 ||
		!FMath::IsFinite(Definition->MinimumArrivalTravel) || Definition->MinimumArrivalTravel < 0)
		return false;
	const FVector Forward = Definition->bRelativeToArrival ? Arrival.GetRotation().GetForwardVector() : -GateInward;
	const FVector Across(-Forward.Y, Forward.X, 0);
	FVector Origin = Definition->bRelativeToArrival ? Arrival.GetLocation() : YardCenter;
	Origin.Z = YardCenter.Z;
	const FVector Wanted = Origin + Across * Definition->YardOffset.X + Forward * Definition->YardOffset.Y;
	const int32 Rings = FMath::FloorToInt(Definition->SearchRadius / 150);
	for (int32 Ring = 0; Ring <= Rings; ++Ring)
	{
		for (int32 X = -Ring; X <= Ring; ++X)
		{
			for (int32 Y = -Ring; Y <= Ring; ++Y)
			{
				if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) != Ring)
					continue;
				const FVector Desired = Wanted + Across * (X * 150) + Forward * (Y * 150);
				FVector Floor, Center;
				float Travel = 0;
				TArray<FVector> Approach, Remaining;
				const AActor* CoverContext = Definition->bRelativeToArrival ? nullptr : &Player;
				if (!ClearOfEncounters(Desired, FlowEncounters, Definition->EncounterClearance, CoverContext) ||
					(!Definition->bRelativeToArrival && !IsInsideMissionPerimeter(Desired, Perimeter)) ||
					(!Definition->bRelativeToArrival && (GateApron.IsInsideXY(Desired) || OuterGateApron.IsInsideXY(Desired))) ||
					Buildings.ContainsByPredicate([&](const auto& B)
					{
						return B.Footprint.ExpandBy(Player.GetCapsuleComponent()->GetScaledCapsuleRadius()).IsInsideXY(
						B.Building->GetActorTransform().InverseTransformPosition(Desired));
					}) ||
					!WMissionPlacement::ProjectStandingPoint(Player, Desired, Floor, Center) ||
					!ClearOfEncounters(Floor, FlowEncounters, Definition->EncounterClearance, CoverContext) ||
					!WMissionPlacement::CompletePath(Player, Arrival.GetLocation(), Floor, &Travel, &Approach) ||
					Travel < Definition->MinimumArrivalTravel || !WMissionPlacement::CompletePath(Player, Floor, YardCenter, nullptr, &Remaining))
					continue;
				if (Definition->bBetweenEncounters)
				{
					// 경로상의 공간 순서만 비교한다. 적 처치/목표 보고를 보상 생성 조건으로 추가하지 않는다.
					const bool bPassed = FlowOpeningEncounters.ContainsByPredicate([&](const auto& Enemy)
					{
						return IsValid(Enemy) && PassesEncounter(Approach, *Enemy, Player);
					});
					const bool bAhead = FlowEncounters.ContainsByPredicate([&](const auto& Enemy)
					{
						return IsValid(Enemy) && !PassesEncounter(Approach, *Enemy, Player) && PassesEncounter(Remaining, *Enemy, Player);
					});
					if (!bPassed || !bAhead)
						continue;
				}
				if (Definition->bRelativeToArrival)
				{
					// 초회 F도 담장 밖에 둔다. 비차단 보상이므로 대문 바깥 접근로를 사용할 수 있다.
					FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionArrivalOffer), false, &Player);
					if (!IsOutsideBoundary(Floor, Player.GetCapsuleComponent()->GetScaledCapsuleRadius()) ||
						FVector::DistSquared2D(Floor, Arrival.GetLocation()) > FMath::Square(230.f) ||
						GetWorld()->LineTraceTestByChannel(Arrival.GetLocation(), Center, ECC_Visibility, Query))
						continue;
				}
				Out = Floor;
				return true;
			}
		}
	}
	return false;
}
