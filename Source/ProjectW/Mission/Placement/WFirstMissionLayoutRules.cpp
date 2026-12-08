// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirstMissionLayoutRules.h"

#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "PCGComponent.h"
#include "PCGGraph.h"
#include "Elements/PCGCreatePoints.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "MeshSelectors/PCGMeshSelectorWeighted.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#if WITH_EDITOR
#include "Subsystems/PCGSubsystem.h"
#include "HAL/PlatformProcess.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogMissionRules, Log, All);

AWFirstMissionLayoutRules::AWFirstMissionLayoutRules()
{
	// PCG의 공간 등록용 편집 경계다. 렌더 메시나 보행 충돌로 쓰지 않는다.
	auto* Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("LayoutBounds"));
	Bounds->SetBoxExtent(FVector(4200, 3000, 800));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->SetMobility(EComponentMobility::Movable);
	RootComponent = Bounds;
	Decoration = CreateDefaultSubobject<UPCGComponent>(TEXT("SafeDecoration"));
	Decoration->GenerationTrigger = EPCGComponentGenerationTrigger::GenerateOnDemand;
#if WITH_EDITOR
	Decoration->bRegenerateInEditor = false;
#endif
}

void AWFirstMissionLayoutRules::AddMesh(UStaticMesh* Mesh, const FTransform& Transform, bool bRoof)
{
	auto* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transactional);
	AddInstanceComponent(Component);
	Component->SetupAttachment(RootComponent);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetStaticMesh(Mesh);
	Component->SetCollisionProfileName(TEXT("BlockAll"));
	Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (bRoof)
	{
		// 관문 지붕은 스킬 쿼리를 받되 보행면/카메라를 막지 않는다.
		Component->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Component->SetCanEverAffectNavigation(false);
	}
	Component->ComponentTags.Add(TEXT("Mission.Layout.Generated"));
	Component->RegisterComponent();
	Component->SetWorldTransform(Transform);
	GeneratedMeshes.Add(Component);
}

void AWFirstMissionLayoutRules::AddRoute(const TArray<FVector>& Points)
{
	FWMissionReservedRoute Route;
	Route.Points = Points;
	ReservedRoutes.Add(MoveTemp(Route));
}

bool AWFirstMissionLayoutRules::GenerateLayout(int32 Seed)
{
	auto Fail = [](const TCHAR* Reason)
	{
		UE_LOG(LogMissionRules, Error, TEXT("Rule layout rejected: %s"), Reason);
		return false;
	};
	bPlanReady = false;
	const float Unit = FVector::Distance(Straight.Start, Straight.End);
	const float Arm = Corner.End.X;
	if (!Straight.Mesh || !Corner.Mesh || !GateColumn || !GateBeam || !GateRoof || !LanePaving ||
		Buildings.Num() != 3 || Subjects.IsEmpty() || !FMath::IsNearlyEqual(Unit, 300.f, 0.1f) ||
		!Straight.End.Equals(Straight.Start + FVector(Unit, 0, 0), 0.1) ||
		!Corner.Start.Equals(FVector(0, -Arm, 0), 0.1) || !Corner.End.Equals(FVector(Arm, 0, 0), 0.1) ||
		!FMath::IsNearlyEqual(Arm * 2, Unit, 0.1f) || WalkingWidth <= 0 || CombatClearance < 0 ||
		MinimumWidthCells < 11 || MaximumWidthCells > 12 || MinimumWidthCells > MaximumWidthCells || DepthCells != 10 ||
		!GetActorScale3D().Equals(FVector::OneVector) || !GetActorRotation().IsNearlyZero())
		return Fail(TEXT("Missing modules or unsupported connection/cell/transform rules"));
	// 설정한 연결점과 실제 메시 경계를 대조한다. 부재의 임의 스케일 보정은 하지 않는다.
	if (!FMath::IsNearlyEqual(Straight.Mesh->GetBoundingBox().GetSize().X, Unit, 1.0) ||
		!FMath::IsNearlyEqual(GateBeam->GetBoundingBox().GetSize().X, Unit, 1.0) ||
		WalkingWidth > Unit - GateColumn->GetBoundingBox().GetSize().X + 0.1f ||
		GateBeamConnection.Z < 220 || GateRoofConnection.Z + 0.1f < GateBeamConnection.Z + GateBeam->GetBoundingBox().GetSize().Z ||
		Decoration->IsGenerating() || Decoration->IsCleaningUp())
		return Fail(TEXT("Mesh size/clear width/height mismatch or PCG still working"));
	TSet<AActor*> Unique;
	for (const auto& B : Buildings)
	{
		if (!IsValid(B.Building) || B.Building->GetWorld() != GetWorld() || !B.Footprint.IsValid ||
			B.Doors.IsEmpty() || Unique.Contains(B.Building) || B.Building == this ||
			!B.Building->GetRootComponent() || B.Building->GetRootComponent()->Mobility != EComponentMobility::Movable)
			return Fail(TEXT("Invalid building/footprint/entrance"));
		Unique.Add(B.Building);
		for (const auto& Door : B.Doors)
		{
			if (Door.Foot.ContainsNaN() || Door.Threshold.ContainsNaN() ||
				Door.Threshold.Z - Door.Foot.Z > 90 || Door.Threshold.Z < Door.Foot.Z)
				return Fail(TEXT("Entrance rise does not match the existing stair/landing kit"));
		}
	}
	for (const auto& S : Subjects)
	{
		if (!IsValid(S.Subject) || Unique.Contains(S.Subject) || S.Subject->GetWorld() != GetWorld() ||
			S.Subject->IsA<APlayerStart>() || S.Subject->IsA<AWMissionExtractionPoint>() || S.Subject == this ||
			!S.Subject->GetRootComponent() || S.Subject->GetRootComponent()->Mobility != EComponentMobility::Movable ||
			S.YardOffset.ContainsNaN())
			return Fail(TEXT("Invalid/repeated/fixed mission subject"));
		Unique.Add(S.Subject);
	}

	FRandomStream Random(Seed);
	const float Width = Random.RandRange(MinimumWidthCells, MaximumWidthCells) * Unit;
	const float South = -3 * Unit, North = South + DepthCells * Unit;
	const bool bMainNorth = Random.RandRange(0, 1) == 0;
	const FVector Origin = GetActorLocation();
	YardCenter = Origin + FVector(Width * 0.5f, 200, 0);
	TArray<FTransform> BuildingTransforms;
	BuildingTransforms.Emplace(FRotator(0, bMainNorth ? 0 : -90, 0),
		Origin + (bMainNorth ? FVector(Width * 0.5f, North - 600, 0) : FVector(Width - 600, 600, 0)));
	BuildingTransforms.Emplace(FRotator(0, 90, 0), Origin + FVector(450, 600 + Random.RandRange(0, 1) * Unit, 0));
	BuildingTransforms.Emplace(FRotator(0, bMainNorth ? 90 : 180, 0),
		Origin + (bMainNorth ? FVector(Width - 450, 0, 0) : FVector(1500, North - 450, 0)));
	const FBox YardBounds(Origin + FVector(0, South, -10), Origin + FVector(Width, North, 800));
	TArray<FBox> Occupied;
	for (int32 I = 0; I < Buildings.Num(); ++I)
	{
		FBox Box = Buildings[I].Footprint.TransformBy(BuildingTransforms[I]);
		if (Box.Min.X < YardBounds.Min.X + 80 || Box.Max.X > YardBounds.Max.X - 80 ||
			Box.Min.Y < YardBounds.Min.Y + 80 || Box.Max.Y > YardBounds.Max.Y - 80)
			return Fail(TEXT("Building exceeds reserved boundary"));
		Box.Min.Z = -1;
		Box.Max.Z = 1;
		for (const FBox& Other : Occupied)
		{
			if (Other.ExpandBy(80).Intersect(Box))
				return Fail(TEXT("Buildings overlap or leave insufficient separation"));
		}
		Occupied.Add(Box);
	}
	for (const auto& Subject : Subjects)
	{
		FVector Point = YardCenter + Subject.YardOffset;
		Point.Z = 0;
		if (Occupied.ContainsByPredicate([&](const FBox& Box) { return Box.ExpandBy(80).IsInsideOrOn(Point); }))
			return Fail(TEXT("Mission subject overlaps a building"));
	}

	// 계획 검증 뒤에만 기존 미리보기/장식을 정리하고 같은 Actor의 위치를 갱신한다.
	Decoration->CleanupLocalImmediate(true);
	for (UStaticMeshComponent* Mesh : GeneratedMeshes)
	{
		if (IsValid(Mesh))
			Mesh->DestroyComponent();
	}
	GeneratedMeshes.Reset();
	ReservedRoutes.Reset();
	NavigationProbes.Reset();
	bDecorationRequested = false;
	for (int32 I = 0; I < Buildings.Num(); ++I)
	{
		if (!Buildings[I].Building->SetActorTransform(BuildingTransforms[I], false, nullptr, ETeleportType::TeleportPhysics))
			return Fail(TEXT("Building move failed"));
	}
	for (const auto& Subject : Subjects)
	{
		if (!Subject.Subject->SetActorLocation(YardCenter + Subject.YardOffset, false, nullptr, ETeleportType::TeleportPhysics))
			return Fail(TEXT("Subject move failed"));
	}

	// 마당 가장자리에 놓인 주동의 방향을 기준으로 접근 면을 고르고, 모듈 칸 중 관문 한 칸을 예약한다.
	const int32 GateSide = bMainNorth ? 3 : 0;
	const int32 LeftSegments = DepthCells - 1;
	const int32 GateIndex = bMainNorth ? LeftSegments - 2 - Random.RandRange(0, 1) : Random.RandRange(3, 5);
	const FVector Corners[] = {FVector(0, South, 0), FVector(Width, South, 0), FVector(Width, North, 0), FVector(0, North, 0)};
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const FVector From = Origin + Corners[Side], To = Origin + Corners[(Side + 1) % 4];
		const FVector Direction = (To - From).GetSafeNormal();
		const FQuat Rotation = Direction.Rotation().Quaternion();
		const int32 Count = FMath::RoundToInt((FVector::Distance(From, To) - 2 * Arm) / Unit);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Start = From + Direction * (Arm + I * Unit);
			if (Side == GateSide && I == GateIndex)
			{
				GateCenter = Start + Direction * (Unit * 0.5f);
				GateInward = FVector(-Direction.Y, Direction.X, 0);
				AddMesh(GateColumn, FTransform(Rotation, Start));
				AddMesh(GateColumn, FTransform(Rotation, Start + Direction * Unit));
				AddMesh(GateBeam, FTransform(Rotation, Start + Rotation.RotateVector(GateBeamConnection)));
				AddMesh(GateRoof, FTransform(Rotation, Start + Rotation.RotateVector(GateRoofConnection)), true);
			}
			else
				AddMesh(Straight.Mesh, FTransform(Rotation, Start - Rotation.RotateVector(Straight.Start)));
		}
		AddMesh(Corner.Mesh, FTransform(FRotator(0, 90 * (Side + 1), 0), From));
	}
	// 기존 불타는 지름길의 양쪽 경계를 실제 담장으로 유지한다. 북쪽 외부 우회는 항상 열려 있다.
	for (float Y : {-1050.f, -350.f})
	{
		for (int32 I = 0; I < 4; ++I)
			AddMesh(Straight.Mesh, FTransform(FRotator::ZeroRotator, Origin + FVector(-1350 + I * Unit, Y, 0) - Straight.Start));
	}
	const FVector Outside = GateCenter - GateInward * 300;
	NavigationProbes = {YardCenter, GateCenter, Outside};
	AddRoute({Origin + FVector(-1770, -700, 0), Origin + FVector(-200, -700, 0)});
	AddRoute({Origin + FVector(-1770, -700, 0), Origin + FVector(-1600, 150, 0), Origin + FVector(-200, 150, 0), Origin + FVector(-200, -700, 0)});
	if (bMainNorth)
		AddRoute({Origin + FVector(-200, -700, 0), Outside, GateCenter, Origin + FVector(900, GateCenter.Y - Origin.Y, 0), YardCenter});
	else
		AddRoute({Origin + FVector(-200, -700, 0), Origin + FVector(-200, South - 300, 0),
			FVector(Outside.X, Origin.Y + South - 300, Origin.Z), Outside, GateCenter, YardCenter});
	for (int32 I = 0; I < Buildings.Num(); ++I)
	{
		for (const auto& Door : Buildings[I].Doors)
		{
			const FVector Foot = BuildingTransforms[I].TransformPosition(Door.Foot);
			const FVector Threshold = BuildingTransforms[I].TransformPosition(Door.Threshold);
			AddRoute({YardCenter, Foot, Threshold});
			NavigationProbes.Append({Foot, Threshold});
		}
	}
	// 기존 포장 모듈은 접근 길의 평지에만 놓는다. 돌 장식과 분리해 관문 앞 보행 여유를 유지한다.
	const FBox PavingBounds = LanePaving->GetBoundingBox();
	const auto& Approach = ReservedRoutes[2].Points;
	for (int32 I = 1; I < Approach.Num(); ++I)
	{
		FVector Delta = Approach[I] - Approach[I - 1];
		const float Length = Delta.Size2D();
		if (Length < Unit)
			continue;
		const FQuat Rotation = Delta.Rotation().Quaternion();
		for (float D = Unit * 0.5f; D <= Length - Unit * 0.5f; D += Unit)
		{
			const FVector Center = Approach[I - 1] + Delta.GetSafeNormal2D() * D + FVector(0, 0, 0.5f);
			const FVector Pivot(PavingBounds.GetCenter().X, PavingBounds.GetCenter().Y, PavingBounds.Max.Z);
			AddMesh(LanePaving, FTransform(Rotation, Center - Rotation.RotateVector(Pivot)));
		}
	}
	PrepareDecoration(Seed, YardBounds, Occupied);
	bPlanReady = true;
	UE_LOG(LogMissionRules, Log, TEXT("Planned Seed=%d Main=%s Width=%.0f Gate=(%.0f,%.0f) Inward=(%.0f,%.0f) Meshes=%d Decoration=%d"),
		Seed, bMainNorth ? TEXT("North") : TEXT("East"), Width, GateCenter.X, GateCenter.Y,
		GateInward.X, GateInward.Y, GeneratedMeshes.Num(), DecorationPoints.Num());
	return true;
}

void AWFirstMissionLayoutRules::PrepareDecoration(int32 Seed, const FBox& YardBounds, const TArray<FBox>& Occupied)
{
	DecorationPoints.Reset();
	RuntimeGraph = NewObject<UPCGGraph>(this, NAME_None, RF_Transient);
	UPCGCreatePointsSettings* Points = nullptr;
	UPCGStaticMeshSpawnerSettings* Spawner = nullptr;
	auto* PointsNode = RuntimeGraph->AddNodeOfType(Points);
	auto* SpawnerNode = RuntimeGraph->AddNodeOfType(Spawner);
	// 엔진 Create Points의 기본 원점 한 개를 제거해 제외 규칙을 거치지 않은 장식이 생기지 않게 한다.
	Points->PointsToCreate.Reset();
	RuntimeGraph->AddEdge(PointsNode, TEXT("Out"), SpawnerNode, TEXT("In"));
	RuntimeGraph->AddEdge(SpawnerNode, TEXT("Out"), RuntimeGraph->GetOutputNode(), TEXT("Out"));
	Spawner->bSynchronousLoad = true;
	auto* Selector = CastChecked<UPCGMeshSelectorWeighted>(Spawner->MeshSelectorParameters);
	float Radius = 0;
	for (UStaticMesh* Mesh : DecorationMeshes)
	{
		if (!Mesh)
			continue;
		Radius = FMath::Max(Radius, float(Mesh->GetBoundingBox().GetExtent().Size2D()));
		FPCGMeshSelectorWeightedEntry Entry(Mesh, 1);
		Entry.Descriptor.Mobility = EComponentMobility::Movable;
		Entry.Descriptor.BodyInstance.SetCollisionProfileName(TEXT("BlockAll"));
		Entry.Descriptor.bCanEverAffectNavigation = true;
		Selector->MeshEntries.Add(Entry);
	}
	FRandomStream Random(int32(uint32(Seed) ^ 0x5BD1E995u));
	for (int32 Attempt = 0; Attempt < DecorationCount * 40 && DecorationPoints.Num() < DecorationCount && !Selector->MeshEntries.IsEmpty(); ++Attempt)
	{
		const FVector Point(Random.FRandRange(YardBounds.Min.X + 120, YardBounds.Max.X - 120),
			Random.FRandRange(YardBounds.Min.Y + 120, YardBounds.Max.Y - 120), GetActorLocation().Z);
		const float Margin = Radius + CombatClearance;
		if (Occupied.ContainsByPredicate([&](const FBox& Box) { FVector P = Point; P.Z = 0; return Box.ExpandBy(Margin).IsInsideOrOn(P); }) ||
			FVector::DistSquared2D(Point, GateCenter) < FMath::Square(400 + Radius) ||
			Subjects.ContainsByPredicate([&](const auto& S) { return FVector::DistSquared2D(Point, S.Subject->GetActorLocation()) < FMath::Square(200 + Margin); }) ||
			DecorationPoints.ContainsByPredicate([&](const FTransform& T) { return FVector::DistSquared2D(Point, T.GetLocation()) < FMath::Square(2 * Radius + 40); }))
			continue;
		bool bClear = true;
		for (const auto& Route : ReservedRoutes)
		{
			for (int32 I = 1; I < Route.Points.Num(); ++I)
			{
				FVector A = Route.Points[I - 1], B = Route.Points[I], P = Point;
				A.Z = B.Z = P.Z = 0;
				if (FMath::PointDistToSegmentSquared(P, A, B) < FMath::Square(WalkingWidth * 0.5f + Margin))
					bClear = false;
			}
		}
		if (!bClear)
			continue;
		const FTransform Transform(FRotator(0, Random.FRandRange(0, 360), 0), Point);
		DecorationPoints.Add(Transform);
		FPCGPoint& PCGPoint = Points->PointsToCreate.AddDefaulted_GetRef();
		PCGPoint.Transform = Transform;
		PCGPoint.Seed = Random.RandRange(0, MAX_int32);
	}
	Decoration->Seed = Seed;
	Decoration->SetGraphLocal(RuntimeGraph);
}

bool AWFirstMissionLayoutRules::PollGeometryReady()
{
	if (!bPlanReady)
		return false;
	if (!bDecorationRequested)
	{
		bDecorationRequested = true;
		Decoration->GenerateLocal(true);
	}
	return Decoration->bGenerated && !Decoration->IsGenerating() && !Decoration->IsCleaningUp();
}

void AWFirstMissionLayoutRules::RebuildPreview()
{
	if (!GetWorld()->IsGameWorld())
	{
		if (GenerateLayout(PreviewSeed))
			ShowConnections();
	}
}

void AWFirstMissionLayoutRules::ShowConnections()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->IsGameWorld())
		return;
	for (const auto& Route : ReservedRoutes)
	{
		for (int32 I = 1; I < Route.Points.Num(); ++I)
		{
			const FVector A = Route.Points[I - 1] + FVector(0, 0, 10), B = Route.Points[I] + FVector(0, 0, 10);
			DrawDebugLine(GetWorld(), A, B, FColor::Cyan, false, 30, 0, 2);
			const FVector Side = FVector::CrossProduct((B - A).GetSafeNormal2D(), FVector::UpVector) * WalkingWidth * 0.5f;
			DrawDebugLine(GetWorld(), A + Side, B + Side, FColor::Silver, false, 30);
			DrawDebugLine(GetWorld(), A - Side, B - Side, FColor::Silver, false, 30);
		}
	}
	DrawDebugDirectionalArrow(GetWorld(), GateCenter - GateInward * 200 + FVector(0, 0, 70),
		GateCenter + GateInward * 200 + FVector(0, 0, 70), 40, FColor::Yellow, false, 30, 0, 3);
	for (const FVector& Probe : NavigationProbes)
		DrawDebugSphere(GetWorld(), Probe, 20, 8, FColor::Green, false, 30);
#endif
}

#if WITH_EDITOR
bool AWFirstMissionLayoutRules::FinishEditorDecoration()
{
	if (GetWorld()->IsGameWorld())
		return false;
	auto* Subsystem = UPCGSubsystem::GetInstance(GetWorld());
	const double Deadline = FPlatformTime::Seconds() + 20;
	while (!PollGeometryReady() && Subsystem && FPlatformTime::Seconds() < Deadline)
	{
		Subsystem->Tick(0.02f);
		FPlatformProcess::Sleep(0.001f);
	}
	return PollGeometryReady();
}
#endif

bool AWFirstMissionLayoutRules::ValidateNavigation() const
{
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const auto* Data = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	if (!bPlanReady || !Decoration->bGenerated || Decoration->IsGenerating() || !Data)
		return false;
	FNavLocation Start;
	const FVector Extent(45, 45, 150);
	if (!Nav->ProjectPointToNavigation(YardCenter, Start, Extent, Data))
		return false;
	for (const FVector& Probe : NavigationProbes)
	{
		FNavLocation End;
		if (!Nav->ProjectPointToNavigation(Probe, End, Extent, Data) || FVector::DistSquared2D(End.Location, Probe) > FMath::Square(45.0))
		{
			UE_LOG(LogMissionRules, Error, TEXT("Entrance/gate has no walkable surface at %s"), *Probe.ToString());
			return false;
		}
		if (Start.Location.Equals(End.Location, 1))
			continue;
		FPathFindingQuery Query(this, *Data, Start.Location, End.Location);
		Query.SetAllowPartialPaths(false);
		const auto Result = Data->FindPath(Data->GetConfig(), Query);
		if (!Result.IsSuccessful() || Result.IsPartial())
		{
			UE_LOG(LogMissionRules, Error, TEXT("Entrance/gate unreachable at %s"), *Probe.ToString());
			return false;
		}
	}
	UE_LOG(LogMissionRules, Log, TEXT("Verified current navigation: yard/gate/entrance probes=%d"), NavigationProbes.Num());
	return true;
}
