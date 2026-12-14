// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WMissionSeedLayout.h"

#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Math/RandomStream.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "WFirstMissionLayoutRules.h"
#include "WMissionPlacementQuery.h"

DEFINE_LOG_CATEGORY_STATIC(LogMissionPlacement, Log, All);

FName AWMissionSeedLayout::SelectVariantId(int32 Seed) const
{
	TArray<FName> Ids;
	for (const auto& Variant : Variants)
	{
		if (Variant.VariantId.IsNone() || Ids.Contains(Variant.VariantId))
			return NAME_None;
		Ids.Add(Variant.VariantId);
	}
	if (Ids.IsEmpty())
		return NAME_None;

	// 에디터 배열 정렬을 바꿔도 동일한 ID 목록과 시드는 같은 조합을 고른다.
	Ids.Sort(FNameLexicalLess());
	FRandomStream Random(Seed);
	return Ids[Random.RandRange(0, Ids.Num() - 1)];
}

bool AWMissionSeedLayout::TryApply(int32 Seed, const AActor* Extraction)
{
	auto Fail = [this, Seed](const TCHAR* Reason, FName VariantId = NAME_None, const AActor* Actor = nullptr)
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Layout=%s Seed=%d Variant=%s Actor=%s: %s"),
			*LayoutId.ToString(), Seed, *VariantId.ToString(), *GetNameSafe(Actor), Reason);
		return false;
	};
	if (!IsValid(Extraction))
		return Fail(TEXT("Missing extraction"));
	// 기존 조합 경로는 다른 맵의 호환용으로 남기고, 첫 구역만 명시적인 규칙 계획기를 사용한다.
	if (IsValid(Rules))
	{
		const auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		const auto* Data = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
		if (!AppliedVariantId.IsNone() || !IsValid(Entry) || Entry->GetWorld() != GetWorld() ||
			Extraction->GetWorld() != GetWorld() || Rules->GetWorld() != GetWorld() ||
			!Data || Data->GetRuntimeGenerationMode() != ERuntimeGenerationType::Dynamic || !Rules->GenerateLayout(Seed))
			return Fail(TEXT("Invalid rules/fixed entry/navigation or rule plan rejected"));
		AppliedVariantId = TEXT("BuildingRulesV1");
		AppliedExtraction = Extraction;
		UE_LOG(LogMissionPlacement, Log, TEXT("Placed Layout=%s Seed=%d Rules=BuildingRulesV1; awaiting decoration and current navigation"),
			*LayoutId.ToString(), Seed);
		return true;
	}
	const FName ChosenId = SelectVariantId(Seed);
	if (!AppliedVariantId.IsNone() || ChosenId.IsNone() || !IsValid(Entry) || Entry->GetWorld() != GetWorld() ||
		Extraction->GetWorld() != GetWorld())
		return Fail(TEXT("Already applied, invalid variants or fixed entry/extraction"));

	// 전 후보의 대상 집합을 먼저 확인한다. 누락·중복으로 이전 지형이 남는 조합을 거부한다.
	TSet<const AActor*> ExpectedSubjects, ExpectedZones;
	const FWMissionPlacementVariant* Chosen = nullptr;
	bool bFirst = true;
	for (const auto& Variant : Variants)
	{
		TSet<const AActor*> Subjects, Zones;
		TSet<const ATargetPoint*> Anchors;
		auto CheckMoves = [&](const TArray<FWMissionPlacementMove>& Moves, TSet<const AActor*>& Seen)
		{
			for (const auto& Move : Moves)
			{
				const AActor* Subject = Move.Subject;
				const ATargetPoint* Anchor = Move.Anchor;
				const auto* Root = IsValid(Subject) ? Subject->GetRootComponent() : nullptr;
				if (!Root || Root->Mobility != EComponentMobility::Movable || Subject->GetWorld() != GetWorld() ||
					Subject == this || Subject == Extraction || Subject->IsA<APlayerStart>() ||
					Subject->IsA<AWMissionExtractionPoint>() || Subject->IsA<ATargetPoint>() || Seen.Contains(Subject) ||
					!IsValid(Anchor) || Anchor->GetWorld() != GetWorld() || Anchors.Contains(Anchor) ||
					Anchor->GetActorTransform().ContainsNaN())
					return false;
				Seen.Add(Subject);
				Anchors.Add(Anchor);
			}
			return true;
		};
		if (Variant.Moves.IsEmpty() || !CheckMoves(Variant.Moves, Subjects) || !CheckMoves(Variant.ZoneMoves, Zones))
			return Fail(TEXT("Invalid, fixed or repeated subject/anchor"), Variant.VariantId);
		for (const AActor* Zone : Zones)
		{
			if (Subjects.Contains(Zone))
				return Fail(TEXT("Zone is also a gameplay subject"), Variant.VariantId, Zone);
		}
		if (!bFirst && (Subjects.Num() != ExpectedSubjects.Num() || !Subjects.Includes(ExpectedSubjects) ||
			Zones.Num() != ExpectedZones.Num() || !Zones.Includes(ExpectedZones)))
			return Fail(TEXT("Variants must place the same subjects and zones"), Variant.VariantId);
		ExpectedSubjects = MoveTemp(Subjects);
		ExpectedZones = MoveTemp(Zones);
		bFirst = false;
		if (Variant.VariantId == ChosenId)
			Chosen = &Variant;
	}

	const auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const auto* NavData = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
	if (!NavData || (!Chosen->ZoneMoves.IsEmpty() && NavData->GetRuntimeGenerationMode() != ERuntimeGenerationType::Dynamic))
		return Fail(TEXT("Geometry composition requires Dynamic navigation"), ChosenId);

	// 먼저 지형, 이어서 기존 목표 Actor를 옮긴다. 실패하면 적용한 전체 위치를 복원한다.
	TArray<FWMissionPlacementMove> AllMoves = Chosen->ZoneMoves;
	AllMoves.Append(Chosen->Moves);
	TArray<FTransform> OriginalTransforms;
	for (const auto& Move : AllMoves)
	{
		OriginalTransforms.Add(Move.Subject->GetActorTransform());
		if (!Move.Subject->SetActorLocationAndRotation(Move.Anchor->GetActorLocation(), Move.Anchor->GetActorQuat(),
			false, nullptr, ETeleportType::TeleportPhysics))
		{
			for (int32 Index = OriginalTransforms.Num() - 1; Index >= 0; --Index)
				AllMoves[Index].Subject->SetActorTransform(OriginalTransforms[Index], false, nullptr, ETeleportType::TeleportPhysics);
			return Fail(TEXT("Could not move subject"), ChosenId, Move.Subject);
		}
	}
	AppliedVariantId = ChosenId;
	AppliedExtraction = Extraction;
	UE_LOG(LogMissionPlacement, Log, TEXT("Placed Layout=%s Seed=%d Variant=%s Zones=%d Subjects=%d; awaiting current navigation"),
		*LayoutId.ToString(), Seed, *ChosenId.ToString(), Chosen->ZoneMoves.Num(), Chosen->Moves.Num());
	return true;
}

bool AWMissionSeedLayout::IsGeometryReady()
{
	return !IsValid(Rules) || Rules->PollGeometryReady();
}

bool AWMissionSeedLayout::PreparePlayerArrival(ACharacter* Player)
{
	if (bArrivalPrepared || !IsValid(Rules) || !Rules->UsesEntranceArrival())
		return true;
	if (!IsValid(Player) || !IsValid(Entry) || !AppliedExtraction.IsValid() ||
		UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Arrival references or current navigation are not ready"));
		return false;
	}

	const FTransform OriginalPlayer = Player->GetActorTransform();
	FVector SafeFloor, SafeCenter;
	const FVector OriginalFoot = Entry->GetActorLocation() - FVector(0, 0, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (!WMissionPlacement::ProjectStandingPoint(*Player, OriginalFoot, SafeFloor, SafeCenter))
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Arrival original entry has no safe standing capsule foot=%s"), *OriginalFoot.ToString());
		return false;
	}
	if (!WMissionPlacement::CompletePath(*Player, SafeFloor, AppliedExtraction->GetActorLocation()))
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Arrival original entry has no extraction path floor=%s exit=%s"),
			*SafeFloor.ToString(), *AppliedExtraction->GetActorLocation().ToString());
		return false;
	}
	if (!Rules->IsOutsideBoundary(SafeFloor, Player->GetCapsuleComponent()->GetScaledCapsuleRadius()))
	{
		UE_LOG(LogMissionPlacement, Error, TEXT("Arrival fallback entry is inside the outer perimeter"));
		return false;
	}
	FTransform Arrival(Entry->GetActorRotation(), SafeCenter);
	bool bEntrance = Rules->ResolveArrival(*Player, SafeFloor, Arrival);
	Player->GetCharacterMovement()->StopMovementImmediately();
	if (!Player->TeleportTo(Arrival.GetLocation(), Arrival.Rotator()) ||
		!Player->GetActorLocation().Equals(Arrival.GetLocation(), 1.f))
	{
		// 도착 직전 충돌이 달라지면 먼저 검증한 기존 진입점으로 복구한다. 임의의 보정 위치를 채택하지 않는다.
		Arrival = FTransform(Entry->GetActorRotation(), SafeCenter);
		bEntrance = false;
		if (!Player->TeleportTo(Arrival.GetLocation(), Arrival.Rotator()) ||
			!Player->GetActorLocation().Equals(Arrival.GetLocation(), 1.f))
		{
			Player->SetActorTransform(OriginalPlayer, false, nullptr, ETeleportType::TeleportPhysics);
			return false;
		}
	}
	// 기준점은 도착 확정 때 고정한다. 선택 UI를 열거나 플레이어가 움직여도 후속 위치가 바뀌지 않는다.
	AppliedFlowAnchors.Reset();
	for (const auto& Definition : Rules->GetFlowAnchors())
	{
		FVector Point;
		if (!Definition.AnchorId.IsNone() && !AppliedFlowAnchors.Contains(Definition.AnchorId) &&
			Rules->ResolveFlowAnchor(Definition.AnchorId, *Player, Arrival, Point))
		{
			AppliedFlowAnchors.Add(Definition.AnchorId, Point);
			UE_LOG(LogMissionPlacement, Log, TEXT("FlowAnchor Id=%s Floor=%s"), *Definition.AnchorId.ToString(), *Point.ToString());
		}
		else
		{
			UE_LOG(LogMissionPlacement, Warning, TEXT("FlowAnchor unavailable Id=%s; offer retains its legacy offset fallback"),
				*Definition.AnchorId.ToString());
		}
	}
	// PlayerStart는 기본 Static이다. 첫 출동의 런타임 도착점을 기록하는 경우에만 이동 가능하게 바꾼다.
	Entry->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	if (!Entry->SetActorLocationAndRotation(Arrival.GetLocation(), Arrival.Rotator(), false, nullptr, ETeleportType::TeleportPhysics))
	{
		Player->SetActorTransform(OriginalPlayer, false, nullptr, ETeleportType::TeleportPhysics);
		AppliedFlowAnchors.Reset();
		return false;
	}
	if (auto* PC = Cast<APlayerController>(Player->GetController()))
	{
		PC->SetControlRotation(Arrival.Rotator());
		PC->ClientSetRotation(Arrival.Rotator(), true);
	}
	bArrivalPrepared = true;
	UE_LOG(LogMissionPlacement, Log, TEXT("Arrival Layout=%s Entrance=%d Player=%s Center=%s Rotation=%s Extraction=%s"),
		*LayoutId.ToString(), bEntrance, *GetNameSafe(Player), *Arrival.GetLocation().ToString(),
		*Arrival.Rotator().ToString(), *AppliedExtraction->GetActorLocation().ToString());
	return true;
}

bool AWMissionSeedLayout::FindFlowAnchor(FName Id, FVector& Out) const
{
	const auto* Point = AppliedFlowAnchors.Find(Id);
	if (!Point)
		return false;
	Out = *Point;
	return true;
}

bool AWMissionSeedLayout::ValidateAppliedNavigation() const
{
	const auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const auto* NavData = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;
	const auto* Chosen = Variants.FindByPredicate([this](const auto& V) { return V.VariantId == AppliedVariantId; });
	if (!NavData || (!Chosen && !IsValid(Rules)) || AppliedVariantId.IsNone() || !IsValid(Entry) || !AppliedExtraction.IsValid() ||
		UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))
		return false;

	// 최신 기하에서 실제 도착 위치까지 검사한다. 멀리 투영하여 벽 속 배치를 숨기지 않는다.
	const FVector Extent(45, 45, 150);
	FNavLocation Start;
	if (!Navigation->ProjectPointToNavigation(Entry->GetActorLocation(), Start, Extent, NavData))
		return false;
	auto HasPath = [&](const AActor& Destination)
	{
		FNavLocation End;
		if (!Navigation->ProjectPointToNavigation(Destination.GetActorLocation(), End, Extent, NavData) ||
			FVector::DistSquared2D(End.Location, Destination.GetActorLocation()) > FMath::Square(45.0))
		{
			UE_LOG(LogMissionPlacement, Error, TEXT("Navigation Variant=%s Destination=%s: outside walkable surface"),
				*AppliedVariantId.ToString(), *Destination.GetName());
			return false;
		}
		// 진입과 탈출은 별개 위치일 수 있다. 같은 투영점에 도착한 경우만 별도 이동이 필요 없다.
		if (Start.Location.Equals(End.Location, 1.0))
			return true;

		FPathFindingQuery Query(this, *NavData, Start.Location, End.Location);
		Query.SetAllowPartialPaths(false);
		const auto Result = NavData->FindPath(NavData->GetConfig(), Query);
		const bool bValid = Result.IsSuccessful() && !Result.IsPartial();
		UE_LOG(LogMissionPlacement, Log, TEXT("Navigation Variant=%s Destination=%s Complete=%d"),
			*AppliedVariantId.ToString(), *Destination.GetName(), bValid);
		return bValid;
	};
	if (!HasPath(*AppliedExtraction.Get()))
		return false;
	if (IsValid(Rules))
	{
		if (!Rules->ValidateNavigation())
			return false;
		for (const auto& Subject : Rules->GetSubjects())
		{
			if (!IsValid(Subject.Subject) || !HasPath(*Subject.Subject))
				return false;
		}
		UE_LOG(LogMissionPlacement, Log, TEXT("Ready Layout=%s Rules=BuildingRulesV1; current navigation verified before objective registration"),
			*LayoutId.ToString());
		return true;
	}
	for (const auto& Move : Chosen->Moves)
	{
		if (!IsValid(Move.Subject) || !HasPath(*Move.Subject))
			return false;
	}
	UE_LOG(LogMissionPlacement, Log, TEXT("Ready Layout=%s Variant=%s; navigation verified before objective registration"),
		*LayoutId.ToString(), *AppliedVariantId.ToString());
	return true;
}
