// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirePropagation.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"

bool FWFireIgnitionChance::IsValid() const
{
	return FMath::IsFinite(BaseProbability) && BaseProbability >= 0 && BaseProbability <= 1 &&
		FMath::IsFinite(SourceAdditionalProbability) && SourceAdditionalProbability >= 0 && SourceAdditionalProbability <= 1 &&
		FMath::IsFinite(SkillAdditionalProbability) && SkillAdditionalProbability >= 0 && SkillAdditionalProbability <= 1;
}

float FWFireIgnitionChance::GetProbability() const
{
	return IsValid() ? FMath::Clamp(BaseProbability + SourceAdditionalProbability + SkillAdditionalProbability, 0.0f, 1.0f) : 0;
}

FWFireIgnitionChance WFirePropagation::MakeSkillIgnitionChance(const AActor* Source, float SkillAdditionalProbability)
{
	FWFireIgnitionChance Chance;
	if (const auto* Emitter = IsValid(Source) ? Source->FindComponentByClass<UWFireEmitterComponent>() : nullptr)
	{
		Chance.BaseProbability = Emitter->SpreadSettings.IgnitionProbability;
		Chance.SourceAdditionalProbability = Emitter->AdditionalIgnitionProbability;
	}
	Chance.SkillAdditionalProbability = SkillAdditionalProbability;
	return Chance;
}

FVector WFirePropagation::GetSurfacePoint(const AActor* Actor)
{
	const auto* Root = Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
	// 바닥 타일 중심 안에서 광선을 시작하지 않도록 실제 충돌체 위의 표면점을 사용한다.
	return Root ? Root->Bounds.Origin + FVector(0, 0, Root->Bounds.BoxExtent.Z + 3) :
		Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}

void WFirePropagation::TickSpread(AActor* Source, float DeltaTime, float& Elapsed, const FWFireSpreadSettings& Settings,
	float SourceAdditionalProbability)
{
	FWFireIgnitionChance Chance;
	Chance.BaseProbability = Settings.IgnitionProbability;
	Chance.SourceAdditionalProbability = SourceAdditionalProbability;
	if (!IsValid(Source) || !Source->GetWorld() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0 ||
		!FMath::IsFinite(Settings.Interval) || Settings.Interval < 0.1f ||
		!FMath::IsFinite(Settings.Radius) || Settings.Radius <= 0 ||
		!Chance.IsValid() || Chance.GetProbability() <= 0)
		return;

	Elapsed += DeltaTime;
	if (Elapsed < Settings.Interval)
		return;

	// 긴 프레임의 누락된 확산 주기도 하나의 동등한 확률로 합쳐 프레임 수 의존을 피한다.
	const int32 Steps = FMath::FloorToInt(Elapsed / Settings.Interval);
	Elapsed = FMath::Fmod(Elapsed, Settings.Interval);
	const float Probability = 1 - FMath::Pow(1 - Chance.GetProbability(), Steps);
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
		if (!World->LineTraceTestByChannel(Start, End, ECC_Visibility, Query))
			State->TryIgniteWithProbability(Probability);
	}
}
