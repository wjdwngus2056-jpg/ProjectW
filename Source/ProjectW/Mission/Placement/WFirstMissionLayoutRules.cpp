// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirstMissionLayoutRules.h"
#include "WFirstMissionLayoutPlan.h"

#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "PCGComponent.h"
#include "PCGGraph.h"
#include "Elements/PCGCreatePoints.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "MeshSelectors/PCGMeshSelectorWeighted.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WFirePresentationComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "NiagaraSystem.h"
#if WITH_EDITOR
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Subsystems/PCGSubsystem.h"
#include "HAL/PlatformProcess.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogMissionRules, Log, All);

AWFirstMissionLayoutRules::AWFirstMissionLayoutRules()
{
	StatusEffects = CreateDefaultSubobject<UWStatusEffectComponent>(TEXT("StatusEffects"));
	StatusEffects->Parts.Empty();
	// PCG의 공간 등록용 편집 경계다. 렌더 메시나 보행 충돌로 쓰지 않는다.
	auto* Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("LayoutBounds"));
	Bounds->SetBoxExtent(FVector(5400, 4500, 800));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetCanEverAffectNavigation(false);
	Bounds->SetMobility(EComponentMobility::Movable);
	RootComponent = Bounds;
	Decoration = CreateDefaultSubobject<UPCGComponent>(TEXT("SafeDecoration"));
	Decoration->GenerationTrigger = EPCGComponentGenerationTrigger::GenerateOnDemand;
#if WITH_EDITOR
	Decoration->bRegenerateInEditor = false;
#endif
	GateSpread.Radius = 160;
	GateSpread.Interval = 2;
	GateSpread.IgnitionProbability = 0.15f;
}

void AWFirstMissionLayoutRules::AddMesh(UStaticMesh* Mesh, const FTransform& Transform, bool bRoof, bool bCombustible)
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
		Component->SetCollisionResponseToChannel(WCollisionChannels::PlayerCharacter, ECR_Ignore);
		Component->SetCanEverAffectNavigation(false);
	}
	Component->ComponentTags.Add(TEXT("Mission.Layout.Generated"));
	Component->RegisterComponent();
	Component->SetWorldTransform(Transform);
	GeneratedMeshes.Add(Component);
	if (bCombustible)
	{
		Component->ComponentTags.Add(UWFirePresentationComponent::SurfaceMeshTag);
		Component->SetMaterial(0, GateFireMaterials.FindChecked(Mesh));
		Component->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Block);
		auto* State = NewObject<UWStatusPart>(StatusEffects, NAME_None, RF_Transactional);
		State->PartId = Component->GetFName();
		State->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
		StatusEffects->Parts.Add(State);
		// 직접 포인터 임시 참조 대신 저장 가능한 로컬 경로로 생성 부위를 연결한다.
		State->SurfaceComponent.PathToComponent = Component->GetPathName(this);
		State->MaximumBurnResistance = GateBurnResistance;
		State->SpreadSettings = GateSpread;

		GeneratedStatusParts.Add(State);

		auto* Presentation = NewObject<UWFirePresentationComponent>(this, NAME_None, RF_Transactional);
		AddInstanceComponent(Presentation);
		Presentation->PartId = State->PartId;
		Presentation->FlameSystem = GateFlames;
		Presentation->FlameSizeMultiplier = 0.5f;
		Presentation->RegisterComponent();
		GeneratedFirePresentations.Add(Presentation);
	}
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
	if (!Straight.Mesh || !Corner.Mesh || !GateColumn || !GateBeam || !GateRoof ||
		Buildings.Num() != 3 || Subjects.IsEmpty() || !FMath::IsNearlyEqual(Unit, 300.f, 0.1f) ||
		!Straight.End.Equals(Straight.Start + FVector(Unit, 0, 0), 0.1) ||
		!Corner.Start.Equals(FVector(0, -Arm, 0), 0.1) || !Corner.End.Equals(FVector(Arm, 0, 0), 0.1) ||
		!FMath::IsNearlyEqual(Arm * 2, Unit, 0.1f) || WalkingWidth <= 0 || CombatClearance < 0 || GateApronDepth < WalkingWidth ||
		!BuildingPlacementBounds.IsValid || !GetActorLocation().IsNearlyZero() || MainCourtDepth < 600 || SideWallLength < 450 ||
		!GetActorScale3D().Equals(FVector::OneVector) || !GetActorRotation().IsNearlyZero() || !GateFlames ||
		!GateFireMaterials.FindRef(GateColumn) || !GateFireMaterials.FindRef(GateBeam) || !GateFireMaterials.FindRef(GateRoof))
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
			(B.bUseFixedPlacement && (B.FixedPlacement.ContainsNaN() || !B.FixedPlacement.GetScale3D().Equals(FVector::OneVector))) ||
			!B.Building->GetRootComponent() || B.Building->GetRootComponent()->Mobility != EComponentMobility::Movable)
			return Fail(TEXT("Invalid building/footprint/entrance"));
		Unique.Add(B.Building);
		for (const auto& Door : B.Doors)
		{
			const FVector Out = Door.GetOutward();
			if (Door.Foot.ContainsNaN() || Door.Threshold.ContainsNaN() ||
				!FMath::IsFinite(Door.ApproachDistance) || Door.ApproachDistance < 0 ||
				Door.Threshold.Z - Door.Foot.Z > 90 || Door.Threshold.Z < Door.Foot.Z ||
				(Door.ApproachDistance > 0 && (!FMath::IsFinite(Door.ClearWidth) || Door.ClearWidth < 70 ||
					!FMath::IsFinite(Door.InteriorDistance) || Door.InteriorDistance < 75 ||
					FMath::Max(FMath::Abs(Out.X), FMath::Abs(Out.Y)) < 0.999 ||
					!B.Footprint.IsInsideOrOn(Door.Threshold) || !B.Footprint.IsInsideOrOn(Door.GetInterior()))))
				return Fail(TEXT("Entrance rise does not match the existing stair/landing kit"));
		}
	}
	for (const auto& S : Subjects)
	{
		if (!IsValid(S.Subject) || Unique.Contains(S.Subject) || S.Subject->GetWorld() != GetWorld() ||
			S.Subject->IsA<APlayerStart>() || S.Subject->IsA<AWMissionExtractionPoint>() || S.Subject == this ||
			!S.Subject->GetRootComponent() || S.Subject->GetRootComponent()->Mobility != EComponentMobility::Movable ||
			S.YardOffset.ContainsNaN() || !FMath::IsFinite(S.EncounterClearance) || S.EncounterClearance < 0 ||
			S.EncounterYardOffset.ContainsNaN())
			return Fail(TEXT("Invalid/repeated/fixed mission subject"));
		Unique.Add(S.Subject);
	}

	FWFirstMissionLayoutPlan Plan;
	if (!MakeFirstMissionLayoutPlan(Buildings, Subjects, Seed, BuildingPlacementBounds, Unit, WalkingWidth,
		GateApronDepth, CombatClearance, MainCourtDepth, SideWallLength, Plan))
		return Fail(TEXT("Could not fit building candidates, entrances or derived boundary"));

	// 전체 공간 계획을 검증한 뒤에만 월드와 기존 게임플레이 Actor를 변경한다.
	Decoration->CleanupLocalImmediate(true);
	// 표현 구독과 자체 Niagara를 먼저 정리한 뒤 상태·메시를 제거해 이전 시드 참조를 남기지 않는다.
	for (UWFirePresentationComponent* Presentation : GeneratedFirePresentations)
	{
		if (IsValid(Presentation))
			Presentation->DestroyComponent();
	}
	GeneratedFirePresentations.Reset();
	for (UWStatusPart* State : GeneratedStatusParts)
	{
		if (IsValid(State))
			StatusEffects->Parts.Remove(State);
	}
	GeneratedStatusParts.Reset();
	StatusEffects->Parts.Empty();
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
		if (!Buildings[I].Building->GetActorTransform().Equals(Plan.Buildings[I], 0.01) &&
			!Buildings[I].Building->SetActorTransform(Plan.Buildings[I], false, nullptr, ETeleportType::TeleportPhysics))
			return Fail(TEXT("Building move failed"));
	}
	for (int32 I = 0; I < Subjects.Num(); ++I)
	{
		// 같은 시드 미리보기에서 이미 일치한 위치는 다시 이동하지 않는다.
		if (!Subjects[I].Subject->GetActorLocation().Equals(Plan.Subjects[I], 0.01) &&
			!Subjects[I].Subject->SetActorLocation(Plan.Subjects[I], false, nullptr, ETeleportType::TeleportPhysics))
			return Fail(TEXT("Subject move failed"));
	}
	YardCenter = Plan.Yard;
	GateCenter = Plan.Gate;
	GateInward = Plan.Inward;
	GateApron = Plan.Apron;
	OuterGateCenter = Plan.OuterGate;
	OuterGateInward = Plan.OuterInward;
	OuterGateApron = Plan.OuterApron;
	Perimeter = Plan.Perimeter;

	// 길이 경계를 통과할 칸을 관문으로 예약하고 직선/코너의 실제 연결점으로 나머지를 채운다.
	auto Assemble = [&](const TArray<FVector>& Points, bool Closed, int32 GateSide, int32 GateIndex)
	{
		const int32 Edges = Closed ? Points.Num() : Points.Num() - 1;
		for (int32 Side = 0; Side < Edges; ++Side)
		{
			const FVector From = Points[Side], To = Points[(Side + 1) % Points.Num()];
			const FVector Direction = (To - From).GetSafeNormal();
			const FQuat Rotation = Direction.Rotation().Quaternion();
			const float StartTrim = Closed || Side > 0 ? Arm : 0;
			const float EndTrim = Closed || Side < Edges - 1 ? Arm : 0;
			const float CountFloat = (FVector::Distance(From, To) - StartTrim - EndTrim) / Unit;
			if (!FMath::IsNearlyEqual(CountFloat, FMath::RoundToFloat(CountFloat), 0.001f))
				return false;
			const int32 Count = FMath::RoundToInt(CountFloat);
			for (int32 I = 0; I < Count; ++I)
			{
				const FVector Start = From + Direction * (StartTrim + I * Unit);
				if (Side == GateSide && I == GateIndex)
				{
					AddMesh(GateColumn, FTransform(Rotation, Start), false, true);
					AddMesh(GateColumn, FTransform(Rotation, Start + Direction * Unit), false, true);
					AddMesh(GateBeam, FTransform(Rotation, Start + Rotation.RotateVector(GateBeamConnection)), false, true);
					AddMesh(GateRoof, FTransform(Rotation, Start + Rotation.RotateVector(GateRoofConnection)), true, true);
				}
				else
					AddMesh(Straight.Mesh, FTransform(Rotation, Start - Rotation.RotateVector(Straight.Start)));
			}
		}
		for (int32 I = Closed ? 0 : 1; I < (Closed ? Points.Num() : Points.Num() - 1); ++I)
		{
			const FVector A = (Points[(I + Points.Num() - 1) % Points.Num()] - Points[I]).GetSafeNormal();
			const FVector B = (Points[(I + 1) % Points.Num()] - Points[I]).GetSafeNormal();
			bool Joined = false;
			for (int32 Turn = 0; Turn < 4; ++Turn)
			{
				const FQuat R = FRotator(0, Turn * 90, 0).Quaternion();
				const FVector X = R.RotateVector(Corner.Start.GetSafeNormal()), Y = R.RotateVector(Corner.End.GetSafeNormal());
				if ((X.Equals(A, 0.01) && Y.Equals(B, 0.01)) || (X.Equals(B, 0.01) && Y.Equals(A, 0.01)))
				{
					AddMesh(Corner.Mesh, FTransform(R, Points[I]));
					Joined = true;
					break;
				}
			}
			if (!Joined)
				return false;
		}
		return true;
	};
	if (!Assemble(Plan.Perimeter, true, Plan.OuterGateSide, Plan.OuterGateIndex) ||
		!Assemble(Plan.InnerWall, false, 1, Plan.InnerGateIndex))
		return Fail(TEXT("Boundary cannot be filled using unscaled wall connections"));

	// 관문은 발화·진압 상태와 무관하게 열린다. 개구에 별도 적재물이나 차단 영역을 배치하지 않는다.
	const FVector Outside = GateCenter - GateInward * 300;
	const FVector OuterOutside = Plan.OuterGate - Plan.OuterInward * 300;
	const FVector Bypass = Plan.InnerWall[0] + GateInward * 250;
	NavigationProbes = {YardCenter, GateCenter, Outside, GateCenter + GateInward * 300,
		OuterGateCenter, OuterOutside, OuterGateCenter + Plan.OuterInward * 300};
	AddRoute({FVector(-1770, -700, 0), OuterOutside, OuterGateCenter, Outside});
	AddRoute({OuterGateCenter, Bypass, YardCenter});
	AddRoute({Outside, GateCenter, YardCenter});
	for (int32 I = 0; I < Buildings.Num(); ++I)
	{
		for (const auto& Door : Buildings[I].Doors)
		{
			const FVector Foot = Plan.Buildings[I].TransformPosition(Door.Foot);
			const FVector Threshold = Plan.Buildings[I].TransformPosition(Door.Threshold);
			if (Door.ApproachDistance > 0)
			{
				const FVector Approach = Plan.Buildings[I].TransformPosition(Door.GetApproach());
				AddRoute({Approach, Foot, Threshold, Plan.Buildings[I].TransformPosition(Door.GetInterior())});
				NavigationProbes.Add(Approach);
			}
			else
			{
				AddRoute({YardCenter, Foot, Threshold});
				NavigationProbes.Append({Foot, Threshold});
			}
		}
	}
	for (const FVector& Point : Plan.Subjects)
		AddRoute({YardCenter, Point});
	// 예약 경로는 장식 제외와 연결 검사에만 사용한다. 관문 앞 흙바닥에 별도 포장 표식을 만들지 않는다.
	Plan.Occupied.Append(Plan.DoorApproaches);
	PrepareDecoration(Seed, Plan.Bounds, Plan.Occupied);
	bPlanReady = ValidateGateApron() && ValidateGeneratedFireBindings();
	UE_LOG(LogMissionRules, Log, TEXT("Planned Seed=%d RandomBuildings=%d PerimeterCorners=%d InnerGate=%s OuterGate=%s Meshes=%d Decoration=%d FireParts=%d"),
		Seed, Plan.Buildings.Num(), Perimeter.Num(), *GateCenter.ToString(), *OuterGateCenter.ToString(), GeneratedMeshes.Num(), DecorationPoints.Num(), GeneratedStatusParts.Num());
	return bPlanReady;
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
			GateApron.ExpandBy(Margin).IsInsideOrOn(Point + FVector(0, 0, 10)) ||
			OuterGateApron.ExpandBy(Margin).IsInsideOrOn(Point + FVector(0, 0, 10)) ||
			!IsInsideMissionPerimeter(Point, Perimeter) ||
			GeneratedMeshes.ContainsByPredicate([&](const UStaticMeshComponent* M) { return M->Bounds.GetBox().ExpandBy(Margin).IsInsideOrOn(Point + FVector(0, 0, 40)); }) ||
			FVector::DistSquared2D(Point, GateCenter) < FMath::Square(400 + Radius) ||
			// 교전 자리의 PCG 장식도 동일한 여유를 비워 예고 시야와 횡이동 공간을 보존한다.
			Subjects.ContainsByPredicate([&](const auto& S) { return FVector::DistSquared2D(Point, S.Subject->GetActorLocation()) < FMath::Square(FMath::Max(200.f, S.EncounterClearance) + Margin); }) ||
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
		PCGPoint.Seed = int32(Random.GetUnsignedInt() & 0x7fffffffu);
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
		{
			PollGeometryReady();
			ShowConnections();
		}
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
	DrawDebugBox(GetWorld(), GateApron.GetCenter(), GateApron.GetExtent(), FColor::Yellow, false, 30, 0, 2);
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
	if (!bPlanReady || !Decoration->bGenerated || Decoration->IsGenerating() || !Data || !ValidateGateApron())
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
	return ValidateDoorPaths(*Nav, *Data);
}

bool AWFirstMissionLayoutRules::ValidateDoorPaths(const UNavigationSystemV1& Nav, const ANavigationData& Data) const
{
	const auto FindPath = [&](const FTransform& Transform, const FVector& From, const FVector& To)
	{
		FNavLocation Start, End;
		const FVector Extent(30, 30, 45);
		if (!Nav.ProjectPointToNavigation(Transform.TransformPosition(From), Start, Extent, &Data) ||
			!Nav.ProjectPointToNavigation(Transform.TransformPosition(To), End, Extent, &Data))
			return FNavPathSharedPtr();

		FPathFindingQuery Query(this, Data, Start.Location, End.Location);
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Result = Data.FindPath(Data.GetConfig(), Query);
		return Result.IsSuccessful() && !Result.IsPartial() ? Result.Path : FNavPathSharedPtr();
	};
	for (const FWMissionRuleBuilding& Building : Buildings)
	{
		const FTransform Transform = Building.Building->GetActorTransform();
		const FWMissionDoorConnection* Front = nullptr;
		for (const FWMissionDoorConnection& Door : Building.Doors)
		{
			if (Door.ApproachDistance <= 0)
				continue;
			const FVector Out = Door.GetOutward();
			const FVector Right(-Out.Y, Out.X, 0);
			// 경로가 문턱 평면의 실제 개구를 지나야 한다. 외부에서 다른 문으로 돌아가는 완전 경로는 실패다.
			const auto CrossesDoor = [&](const FNavPathSharedPtr& Path, bool bEntering)
			{
				if (!Path.IsValid())
					return false;
				const auto& Points = Path->GetPathPoints();
				for (int32 Index = 1; Index < Points.Num(); ++Index)
				{
					const FVector A = Transform.InverseTransformPosition(Points[Index - 1].Location) - Door.Threshold;
					const FVector B = Transform.InverseTransformPosition(Points[Index].Location) - Door.Threshold;
					const double ADistance = FVector::DotProduct(A, Out);
					const double BDistance = FVector::DotProduct(B, Out);
					if (bEntering ? (ADistance < 0 || BDistance >= 0) : (ADistance > 0 || BDistance <= 0))
						continue;
					const FVector Crossing = FMath::Lerp(A, B, ADistance / (ADistance - BDistance));
					return FMath::Abs(FVector::DotProduct(Crossing, Right)) < Door.ClearWidth * 0.5f && FMath::Abs(Crossing.Z) <= 40;
				}
				return false;
			};
			const FVector Inside = Door.GetInterior();
			const FVector Approach = Door.GetApproach();
			if (!CrossesDoor(FindPath(Transform, Approach, Inside), true) ||
				!CrossesDoor(FindPath(Transform, Inside, Approach), false))
			{
				UE_LOG(LogMissionRules, Error, TEXT("Door opening traversal failed: %s at %s"), *GetNameSafe(Building.Building), *Door.Threshold.ToString());
				return false;
			}
			if (!Front)
			{
				Front = &Door;
				continue;
			}
			const auto Interior = FindPath(Transform, Front->GetInterior(), Inside);
			if (!Interior.IsValid() || Interior->GetPathPoints().ContainsByPredicate([&](const FNavPathPoint& Point)
			{
				const FVector Local = Transform.InverseTransformPosition(Point.Location);
				return FVector::DotProduct(Local - Front->Threshold, Front->GetOutward()) > 0 ||
					FVector::DotProduct(Local - Door.Threshold, Out) > 0 || FMath::Abs(Local.Z - Inside.Z) > 40;
			}))
			{
				UE_LOG(LogMissionRules, Error, TEXT("Doorways have no adjoining indoor route: %s"), *GetNameSafe(Building.Building));
				return false;
			}
		}
	}
	return true;
}

#if WITH_EDITOR
bool AWFirstMissionLayoutRules::ValidateDoorTraversal(const ACharacter* Character) const
{
	if (!IsValid(Character) || Character->GetWorld() != GetWorld() || !bPlanReady)
		return false;
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* Data = Nav ? Nav->GetNavDataForProps(Movement->GetNavAgentPropertiesRef(), YardCenter) : nullptr;
	if (!Data || !ValidateDoorPaths(*Nav, *Data))
		return false;

	const FCollisionQueryParams Params(SCENE_QUERY_STAT(MissionDoor), false, Character);
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	for (const FWMissionRuleBuilding& Building : Buildings)
	{
		const FTransform Transform = Building.Building->GetActorTransform();
		for (const FWMissionDoorConnection& Door : Building.Doors)
		{
			if (Door.ApproachDistance <= 0)
				continue;
			const FVector Inside = Transform.TransformPosition(Door.GetInterior());
			const FVector Approach = Transform.TransformPosition(Door.GetApproach());
			const FVector Lift(0, 0, Inside.Z - Approach.Z);
			const FVector CenterOffset(0, 0, HalfHeight + 2.5);
			FHitResult Hit;
			if (2 * Radius >= Door.ClearWidth || GetWorld()->SweepSingleByChannel(Hit,
				Approach + Lift + CenterOffset, Inside + CenterOffset, FQuat::Identity, Channel, Shape, Params, Responses))
			{
				UE_LOG(LogMissionRules, Error, TEXT("Door capsule clearance failed: %s at %s hit=%s"),
					*Character->GetName(), *Door.Threshold.ToString(), *GetNameSafe(Hit.GetComponent()));
				return false;
			}

			// 실제 단순 충돌 계단의 각 단과 바닥 높이를 이동 컴포넌트의 최대 단차와 비교한다.
			const int32 Samples = FMath::CeilToInt(FVector::Dist2D(Approach, Inside) / 8);
			double PreviousZ = Approach.Z;
			for (int32 Index = 0; Index <= Samples; ++Index)
			{
				FVector Point = FMath::Lerp(Approach, Inside, double(Index) / Samples);
				Point.Z = Approach.Z;
				if (!GetWorld()->LineTraceSingleByChannel(Hit, Point + Lift + FVector(0, 0, 25), Point - FVector(0, 0, 25), Channel, Params, Responses) ||
					!Movement->IsWalkable(Hit) || FMath::Abs(Hit.ImpactPoint.Z - PreviousZ) > Movement->MaxStepHeight)
				{
					UE_LOG(LogMissionRules, Error, TEXT("Door stair/floor failed: %s at %s previous=%.2f hit=%.2f component=%s"),
						*Character->GetName(), *Point.ToString(), PreviousZ, Hit.ImpactPoint.Z, *GetNameSafe(Hit.GetComponent()));
					return false;
				}
				PreviousZ = Hit.ImpactPoint.Z;
			}
			if (FMath::Abs(PreviousZ - Inside.Z) > 5)
				return false;
		}
	}
	UE_LOG(LogMissionRules, Log, TEXT("Door routes/capsules verified: %s radius=%.1f halfHeight=%.1f maxStep=%.1f"),
		*Character->GetName(), Radius, HalfHeight, Movement->MaxStepHeight);
	return true;
}
#endif

bool AWFirstMissionLayoutRules::ValidateGateApron() const
{
	if (!GateApron.IsValid || !OuterGateApron.IsValid)
		return false;
	// 전체 AABB는 L자 벽과 돌 인스턴스 사이의 빈 공간도 채우므로 실제 UCX 충돌체로 판정한다.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionGateApron), false);
	// 관문 앞 소품도 예외로 두지 않는다. 불의 유무와 통행 판정은 분리한다.
	for (const FBox& Apron : {GateApron, OuterGateApron})
	{
		TArray<FOverlapResult> Results;
		if (GetWorld()->OverlapMultiByObjectType(Results, Apron.GetCenter(), FQuat::Identity, Objects,
			FCollisionShape::MakeBox(Apron.GetExtent() - FVector(0.1)), Query))
		{
			UE_LOG(LogMissionRules, Error, TEXT("Gate apron obstructed by %s"), *GetNameSafe(Results[0].GetComponent()));
			return false;
		}
	}
	return true;
}

bool AWFirstMissionLayoutRules::ValidateGeneratedFireBindings() const
{
	if (GeneratedStatusParts.IsEmpty() || GeneratedStatusParts.Num() != GeneratedFirePresentations.Num())
		return false;
	TSet<const UPrimitiveComponent*> Seen;
	for (int32 I = 0; I < GeneratedStatusParts.Num(); ++I)
	{
		const UWStatusPart* State = GeneratedStatusParts[I];
		const UWFirePresentationComponent* Presentation = GeneratedFirePresentations[I];
		const UPrimitiveComponent* Surface = IsValid(State) ? State->GetSurfacePrimitive() : nullptr;
		if (!Surface || Surface->GetOwner() != this || Seen.Contains(Surface) ||
			!Surface->ComponentHasTag(UWFirePresentationComponent::SurfaceMeshTag) ||
			UWStatusPart::FindForSurface(Surface) != State || !IsValid(Presentation) ||
			Presentation->GetOwner() != this || Presentation->PartId != State->PartId || !Presentation->FlameSystem)
			return false;
		Seen.Add(Surface);
	}
	for (const UStaticMeshComponent* Mesh : GeneratedMeshes)
	{
		if (!IsValid(Mesh) || (Mesh->ComponentHasTag(UWFirePresentationComponent::SurfaceMeshTag) != Seen.Contains(Mesh)) ||
			(!Seen.Contains(Mesh) && UWStatusPart::FindForSurface(Mesh)))
			return false;
	}
	return true;
}
