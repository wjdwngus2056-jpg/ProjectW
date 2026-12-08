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
	float SourceAdditionalProbability, const UWFireStateComponent* SourceState)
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

	// 긴 프레임은 누락된 주기를 같은 누적 확률로 합친다. 부위별로 한 번씩만 시도한다.
	const int32 Steps = FMath::FloorToInt(Elapsed / Settings.Interval);
	Elapsed = FMath::Fmod(Elapsed, Settings.Interval);
	const float Probability = 1 - FMath::Pow(1 - Chance.GetProbability(), Steps);
	UWorld* World = Source->GetWorld();
	const bool bSourcePart = SourceState && SourceState->HasExplicitSurface() && SourceState->GetSurfacePrimitive();
	const FBox SourceBounds = SourceState ? SourceState->GetSurfaceBounds() : FBox(GetSurfacePoint(Source), GetSurfacePoint(Source));
	const FVector Origin = bSourcePart ? SourceBounds.GetCenter() : GetSurfacePoint(Source);
	const float SearchRadius = Settings.Radius + (bSourcePart ? SourceBounds.GetExtent().Size() : 0);
	TArray<FOverlapResult> Hits;
	// 부위 발화원은 같은 Actor의 다른 메시도 후보로 삼는다. 몬스터/기존 단일 표면은 자기 Actor를 제외한다.
	World->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(SearchRadius),
		FCollisionQueryParams(SCENE_QUERY_STAT(FireSpreadCandidates), false, bSourcePart ? nullptr : Source));
	TSet<UWFireStateComponent*> Visited;
	for (const FOverlapResult& Hit : Hits)
	{
		UWFireStateComponent* State = UWFireStateComponent::FindForSurface(Hit.GetComponent());
		if (!State || State == SourceState || Visited.Contains(State))
			continue;
		Visited.Add(State);
		if (!State->CanIgnite())
			continue;

		FVector Start = Origin;
		FVector End = GetSurfacePoint(State->GetOwner());
		// 긴 지붕의 중심이 아니라 가까운 실제 부위 표면 사이의 거리로 확산한다.
		if (bSourcePart || State->HasExplicitSurface())
		{
			const FBox TargetBounds = State->GetSurfaceBounds();
			Start = bSourcePart ? SourceBounds.GetClosestPointTo(TargetBounds.GetCenter()) : Origin;
			End = TargetBounds.GetClosestPointTo(Start);
			if (bSourcePart)
				SourceState->GetSurfacePrimitive()->GetClosestPointOnCollision(End, Start);
			if (const auto* TargetSurface = State->GetSurfacePrimitive())
				TargetSurface->GetClosestPointOnCollision(Start, End);
		}
		if (FVector::DistSquared(Start, End) > FMath::Square(Settings.Radius))
			continue;

		FCollisionQueryParams Query(SCENE_QUERY_STAT(FireSpreadSight), false);
		if (bSourcePart)
			Query.AddIgnoredComponent(SourceState->GetSurfacePrimitive());
		else
			Query.AddIgnoredActor(Source);
		if (State->HasExplicitSurface())
			Query.AddIgnoredComponent(State->GetSurfacePrimitive());
		else
			Query.AddIgnoredActor(State->GetOwner());
		// 같은 건물의 불연 벽도 시야 차단에 남긴다. 맞닿은 부위는 연결 표면에서 곧바로 확산할 수 있다.
		if (Start.Equals(End, 0.1) || !World->LineTraceTestByChannel(Start, End, ECC_Visibility, Query))
			State->TryIgniteWithProbability(Probability);
	}
}
