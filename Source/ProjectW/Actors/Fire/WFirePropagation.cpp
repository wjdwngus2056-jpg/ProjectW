// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirePropagation.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"

FVector WFirePropagation::GetSurfacePoint(const AActor* Actor)
{
	const auto* Root = Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
	// 바닥 타일 중심 안에서 광선을 시작하지 않도록 실제 충돌체 위의 표면점을 사용한다.
	return Root ? Root->Bounds.Origin + FVector(0, 0, Root->Bounds.BoxExtent.Z + 3) :
		Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}

void WFirePropagation::TickSpread(AActor* Source, float DeltaTime, float& Elapsed, const FWFireSpreadSettings& Settings)
{
	if (!IsValid(Source) || !Source->GetWorld() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0 ||
		!FMath::IsFinite(Settings.Interval) || Settings.Interval < 0.1f ||
		!FMath::IsFinite(Settings.Radius) || Settings.Radius <= 0 ||
		!FMath::IsFinite(Settings.IgnitionProbability) || Settings.IgnitionProbability <= 0 || Settings.IgnitionProbability > 1)
		return;

	Elapsed += DeltaTime;
	if (Elapsed < Settings.Interval)
		return;

	// 긴 프레임의 누락된 확산 주기도 하나의 동등한 확률로 합쳐 프레임 수 의존을 피한다.
	const int32 Steps = FMath::FloorToInt(Elapsed / Settings.Interval);
	Elapsed = FMath::Fmod(Elapsed, Settings.Interval);
	const float Probability = 1 - FMath::Pow(1 - Settings.IgnitionProbability, Steps);
	UWorld* World = Source->GetWorld();
	const FVector Start = GetSurfacePoint(Source);
	TArray<FOverlapResult> Hits;
	World->OverlapMultiByObjectType(Hits, Start, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Settings.Radius),
		FCollisionQueryParams(SCENE_QUERY_STAT(FireSpreadCandidates), false, Source));
	TSet<AActor*> Visited;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!IsValid(Target) || Target == Source || Visited.Contains(Target))
			continue;

		Visited.Add(Target);
		auto* State = Target->FindComponentByClass<UWFireStateComponent>();
		if (!State || !State->CanIgnite())
			continue;

		// 범위에 걸친 긴 오브젝트도 실제 표면점의 거리를 확인한다. 벽 너머 확산은 차단한다.
		const FVector End = GetSurfacePoint(Target);
		if (FVector::DistSquared(Start, End) > FMath::Square(Settings.Radius))
			continue;

		FCollisionQueryParams Query(SCENE_QUERY_STAT(FireSpreadSight), false, Source);
		Query.AddIgnoredActor(Target);
		if (!World->LineTraceTestByChannel(Start, End, ECC_Visibility, Query) && FMath::FRand() < Probability)
			State->TryIgnite();
	}
}
