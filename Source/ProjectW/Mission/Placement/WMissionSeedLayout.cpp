// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WMissionSeedLayout.h"

#include "Components/SceneComponent.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/PlayerStart.h"
#include "Math/RandomStream.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"

DEFINE_LOG_CATEGORY_STATIC(LogMissionPlacement, Log, All);

bool AWMissionSeedLayout::TryApply(int32 Seed, const AActor& Extraction) const
{
	auto Fail = [this, Seed](const TCHAR* Reason, FName VariantId = NAME_None, const AActor* Actor = nullptr)
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Layout=%s Seed=%d Variant=%s Actor=%s: %s"),
			*LayoutId.ToString(), Seed, *VariantId.ToString(), *GetNameSafe(Actor), Reason);
		return false;
	};

	if (!IsValid(Entry) || Entry->GetWorld() != GetWorld() || Variants.IsEmpty())
	{
		return Fail(TEXT("Missing fixed entry or placement variants"));
	}

	// 후보마다 같은 액터를 한 번씩 배치한다. 누락된 액터가 기존 위치에 남아 길을 막는 경우를 방지한다.
	TSet<FName> VariantIds;
	TSet<const AActor*> ExpectedSubjects;
	TArray<const FWMissionPlacementVariant*> OrderedVariants;
	for (const FWMissionPlacementVariant& Variant : Variants)
	{
		if (Variant.VariantId.IsNone() || VariantIds.Contains(Variant.VariantId) || Variant.Moves.IsEmpty())
		{
			return Fail(TEXT("Empty variant or duplicate variant ID"), Variant.VariantId);
		}

		TSet<const AActor*> Subjects;
		TSet<const ATargetPoint*> Anchors;
		for (const FWMissionPlacementMove& Move : Variant.Moves)
		{
			const AActor* Subject = Move.Subject;
			const ATargetPoint* Anchor = Move.Anchor;
			const USceneComponent* Root = IsValid(Subject) ? Subject->GetRootComponent() : nullptr;
			if (!Root || Root->Mobility != EComponentMobility::Movable || Subject->GetWorld() != GetWorld() ||
				Subject == this || Subject == &Extraction || Subject->IsA<APlayerStart>() ||
				Subject->IsA<AWMissionExtractionPoint>() || Subject->IsA<ATargetPoint>() || Subjects.Contains(Subject))
			{
				return Fail(TEXT("Invalid, fixed or repeated subject"), Variant.VariantId, Subject);
			}

			if (!IsValid(Anchor) || Anchor->GetWorld() != GetWorld() || Anchors.Contains(Anchor))
			{
				return Fail(TEXT("Missing or repeated target point"), Variant.VariantId, Anchor);
			}

			Subjects.Add(Subject);
			Anchors.Add(Anchor);
		}

		if (ExpectedSubjects.IsEmpty())
		{
			ExpectedSubjects = MoveTemp(Subjects);
		}
		else if (Subjects.Num() != ExpectedSubjects.Num() || !Subjects.Includes(ExpectedSubjects))
		{
			return Fail(TEXT("Variants must move the same subjects"), Variant.VariantId);
		}

		VariantIds.Add(Variant.VariantId);
		OrderedVariants.Add(&Variant);
	}

	OrderedVariants.Sort([](const FWMissionPlacementVariant& Left, const FWMissionPlacementVariant& Right)
	{
		return Left.VariantId.LexicalLess(Right.VariantId);
	});
	FRandomStream Random(Seed);
	const FWMissionPlacementVariant& Chosen = *OrderedVariants[Random.RandRange(0, OrderedVariants.Num() - 1)];

	// 저장된 NavMesh에서 지름길이 닫혀 있어도 진입점으로부터 완전한 경로가 필요하다.
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
	if (!NavData)
	{
		return Fail(TEXT("No navigation mesh"), Chosen.VariantId);
	}

	const FVector ProjectionExtent(45.0, 45.0, 150.0);
	FNavLocation Start;
	if (!Navigation->ProjectPointToNavigation(Entry->GetActorLocation(), Start, ProjectionExtent, NavData))
	{
		return Fail(TEXT("Entry point is outside the navigation mesh"), Chosen.VariantId, Entry);
	}

	auto HasCompletePath = [this, Navigation, NavData, &Start, &ProjectionExtent](const AActor& Destination)
	{
		FNavLocation End;
		if (!Navigation->ProjectPointToNavigation(Destination.GetActorLocation(), End, ProjectionExtent, NavData))
		{
			return false;
		}

		FPathFindingQuery Query(this, *NavData, Start.Location, End.Location);
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Result = NavData->FindPath(NavData->GetConfig(), Query);
		return Result.IsSuccessful() && !Result.IsPartial();
	};

	if (!HasCompletePath(Extraction))
	{
		return Fail(TEXT("No complete path to extraction"), Chosen.VariantId, &Extraction);
	}

	for (const FWMissionPlacementMove& Move : Chosen.Moves)
	{
		if (!HasCompletePath(*Move.Anchor))
		{
			return Fail(TEXT("No complete path to target point"), Chosen.VariantId, Move.Anchor);
		}
	}

	// 이동은 기존 액터·크기·목표 ID를 유지한다. 중간에 실패하면 이미 옮긴 위치도 복원한다.
	TArray<FTransform> OriginalTransforms;
	for (const FWMissionPlacementMove& Move : Chosen.Moves)
	{
		OriginalTransforms.Add(Move.Subject->GetActorTransform());
		if (!Move.Subject->SetActorLocationAndRotation(Move.Anchor->GetActorLocation(), Move.Anchor->GetActorQuat(),
			false, nullptr, ETeleportType::TeleportPhysics))
		{
			for (int32 Index = OriginalTransforms.Num() - 1; Index >= 0; --Index)
			{
				Chosen.Moves[Index].Subject->SetActorTransform(OriginalTransforms[Index], false, nullptr, ETeleportType::TeleportPhysics);
			}

			return Fail(TEXT("Could not move subject"), Chosen.VariantId, Move.Subject);
		}
	}

	UE_LOG(LogMissionPlacement, Log, TEXT("Applied Layout=%s Seed=%d Variant=%s Subjects=%d"),
		*LayoutId.ToString(), Seed, *Chosen.VariantId.ToString(), Chosen.Moves.Num());
	return true;
}
