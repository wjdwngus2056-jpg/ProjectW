// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirstMissionLayoutPlan.h"
#include "WFirstMissionLayoutRules.h"

namespace
{
	bool OverlapsXY(const FBox& A, const FBox& B)
	{
		return A.Max.X > B.Min.X + 0.1 && A.Min.X < B.Max.X - 0.1 &&
			A.Max.Y > B.Min.Y + 0.1 && A.Min.Y < B.Max.Y - 0.1;
	}

	FBox FlatBox(const FVector& A, const FVector& B, float Margin)
	{
		return FBox(FVector(FMath::Min(A.X, B.X) - Margin, FMath::Min(A.Y, B.Y) - Margin, -1),
			FVector(FMath::Max(A.X, B.X) + Margin, FMath::Max(A.Y, B.Y) + Margin, 1));
	}

	FBox MakeApron(const FVector& Gate, const FVector& Inward, float Depth, float HalfWidth)
	{
		FBox Box(ForceInit);
		const FVector Across(-Inward.Y, Inward.X, 0);
		for (float D : {80.f, Depth})
		{
			Box += Gate - Inward * D + Across * HalfWidth + FVector(0, 0, 10);
			Box += Gate - Inward * D - Across * HalfWidth + FVector(0, 0, 240);
		}
		return Box;
	}

	bool PointLess(const FIntPoint& A, const FIntPoint& B)
	{
		return A.X == B.X ? A.Y < B.Y : A.X < B.X;
	}
}

bool IsInsideMissionPerimeter(const FVector& P, const TArray<FVector>& Polygon)
{
	bool Inside = false;
	for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
	{
		const FVector& A = Polygon[I];
		const FVector& B = Polygon[J];
		if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
			Inside = !Inside;
	}
	return Inside;
}

bool MakeFirstMissionLayoutPlan(const TArray<FWMissionRuleBuilding>& Definitions,
	const TArray<FWMissionRuleSubject>& Subjects, int32 Seed, const FBox& Region,
	float Unit, float Walk, float ApronDepth, float Extra, float CourtDepth, float SideLength, FWFirstMissionLayoutPlan& Out)
{
	Out = FWFirstMissionLayoutPlan();
	FRandomStream Random(Seed);
	FVector Front = FVector::ZeroVector, Across = FVector::ZeroVector;
	TArray<FBox> InnerBarriers;
	// 완성 배치 목록을 뽑지 않는다. 실제 외곽/문 앞 여유가 맞는 건물 후보를 순서대로 채택한다.
	for (int32 Index = 0; Index < Definitions.Num(); ++Index)
	{
		const auto& Definition = Definitions[Index];
		bool Accepted = false;
		for (int32 Attempt = 0; Attempt < (Definition.bUseFixedPlacement ? 1 : 512); ++Attempt)
		{
			const int32 Inset = Index == 0 ? 4 : 2;
			const FTransform Pose = Definition.bUseFixedPlacement ? Definition.FixedPlacement : FTransform(
				FRotator(0, 90 * Random.RandRange(0, 3), 0),
				FVector(Random.RandRange(FMath::FloorToInt(Region.Min.X / Unit) + Inset, FMath::CeilToInt(Region.Max.X / Unit) - Inset) * Unit,
					Random.RandRange(FMath::FloorToInt(Region.Min.Y / Unit) + Inset, FMath::CeilToInt(Region.Max.Y / Unit) - Inset) * Unit, 0));
			FBox Box = Definition.Footprint.TransformBy(Pose);
			Box.Min.Z = -1;
			Box.Max.Z = 1;
			if (Box.Min.X < Region.Min.X + Unit || Box.Max.X > Region.Max.X - Unit ||
				Box.Min.Y < Region.Min.Y + Unit || Box.Max.Y > Region.Max.Y - Unit ||
				Out.Occupied.ContainsByPredicate([&](const FBox& B) { return OverlapsXY(B.ExpandBy(Walk + 33), Box); }) ||
				Out.DoorApproaches.ContainsByPredicate([&](const FBox& B) { return OverlapsXY(B, Box); }))
				continue;
			TArray<FBox> Approaches;
			for (const auto& Door : Definition.Doors)
			{
				if (Door.ApproachDistance > 0)
					Approaches.Add(FlatBox(Pose.TransformPosition(Door.Foot), Pose.TransformPosition(Door.GetApproach()), Walk * 0.5f));
			}
			if (Index == 0)
			{
				const auto& Door = Definition.Doors[0];
				const FVector Foot = Pose.TransformPosition(Door.Foot);
				Front = Pose.TransformVectorNoScale(Door.Foot - Door.Threshold).GetSafeNormal2D();
				Across = FVector(-Front.Y, Front.X, 0);
				if (FMath::Max(FMath::Abs(Front.X), FMath::Abs(Front.Y)) < 0.999)
					continue;
				Out.Yard = Foot + Front * 450;
				Out.Yard.X = FMath::GridSnap(Out.Yard.X, Unit * 0.5f);
				Out.Yard.Y = FMath::GridSnap(Out.Yard.Y, Unit * 0.5f);
				// 주동의 전면 빈 공간이 안마당과 중문을 만든다. 건물 방향이 바뀌면 이 경계도 함께 바뀐다.
				const float FrontPlane = FMath::CeilToFloat((FVector::DotProduct(Foot, Front) + CourtDepth) / Unit) * Unit;
				FVector A, B;
				if (FMath::Abs(Front.Y) > 0.5)
				{
					const float Left = FMath::FloorToFloat((Box.Min.X - Unit) / Unit) * Unit;
					const float Right = FMath::CeilToFloat((Box.Max.X + Unit) / Unit) * Unit;
					A = FVector(Across.X > 0 ? Left : Right, FrontPlane * Front.Y, 0);
					B = FVector(Across.X > 0 ? Right : Left, FrontPlane * Front.Y, 0);
				}
				else
				{
					const float Low = FMath::FloorToFloat((Box.Min.Y - Unit) / Unit) * Unit;
					const float High = FMath::CeilToFloat((Box.Max.Y + Unit) / Unit) * Unit;
					A = FVector(FrontPlane * Front.X, Across.Y > 0 ? Low : High, 0);
					B = FVector(FrontPlane * Front.X, Across.Y > 0 ? High : Low, 0);
				}
				const int32 Count = FMath::RoundToInt((FVector::Distance(A, B) - Unit) / Unit);
				Out.InnerGateIndex = FMath::Clamp(FMath::RoundToInt(FVector::DotProduct(Foot - A, Across) / Unit) - 1, 0, Count - 1);
				Out.Gate = A + Across * ((Out.InnerGateIndex + 1) * Unit);
				Out.Inward = -Front;
				Out.Apron = MakeApron(Out.Gate, Out.Inward, ApronDepth, Walk * 0.5f + Extra);
				Out.InnerWall = {A - Front * SideLength, A, B, B - Front * SideLength};
				FBox Envelope(ForceInit);
				for (const FVector& P : Out.InnerWall)
					Envelope += P;
				Envelope = Envelope.ExpandBy(2 * Unit);
				if (Envelope.Min.X < Region.Min.X || Envelope.Max.X > Region.Max.X ||
					Envelope.Min.Y < Region.Min.Y || Envelope.Max.Y > Region.Max.Y)
					continue;
				InnerBarriers.Reset();
				for (int32 I = 1; I < Out.InnerWall.Num(); ++I)
					InnerBarriers.Add(FlatBox(Out.InnerWall[I - 1], Out.InnerWall[I], Walk * 0.5f + 50));
			}
			else if (OverlapsXY(Box, FlatBox(Out.Yard, Out.Yard, 400)) ||
				InnerBarriers.ContainsByPredicate([&](const FBox& Barrier) { return OverlapsXY(Barrier, Box); }) || OverlapsXY(Box, Out.Apron))
				continue;
			// 정면 마당과 측면 골목의 회전 공간을 담장이나 다른 건물에 양보하지 않는다.
			if (Approaches.ContainsByPredicate([&](const FBox& Approach)
			{
				return Approach.Min.X < Region.Min.X || Approach.Max.X > Region.Max.X ||
					Approach.Min.Y < Region.Min.Y || Approach.Max.Y > Region.Max.Y ||
					Out.Occupied.ContainsByPredicate([&](const FBox& Other) { return OverlapsXY(Other, Approach); }) ||
					InnerBarriers.ContainsByPredicate([&](const FBox& Wall) { return OverlapsXY(Wall, Approach); });
			}))
				continue;
			Out.Buildings.Add(Pose);
			Out.Occupied.Add(Box);
			Out.DoorApproaches.Append(Approaches);
			Accepted = true;
			break;
		}
		if (!Accepted)
			return false;
	}

	// 원본 목표/소품으로 외곽을 먼저 확정하고, 추가 무리는 그 안의 여유만 사용한다.
	Out.Subjects.SetNumZeroed(Subjects.Num());
	TArray<FVector> PlacedSubjects;
	TArray<FVector> BoundarySubjects;
	auto PlaceSubject = [&](int32 Index, bool bInsideBoundary)
	{
		const auto& Subject = Subjects[Index];
		const FVector Wanted = Out.Yard + Across * Subject.YardOffset.X + Front * Subject.YardOffset.Y;
		bool Found = false;
		// 추가 무리는 150cm 후보 격자를 사용해 벽 회피 뒤에도 서로 가까운 자리를 찾는다.
		const float Step = bInsideBoundary ? Unit * 0.5f : Unit;
		for (int32 Ring = 0; Ring <= (bInsideBoundary ? 12 : 6) && !Found; ++Ring)
		{
			for (int32 X = -Ring; X <= Ring && !Found; ++X)
			{
				for (int32 Y = -Ring; Y <= Ring && !Found; ++Y)
				{
					if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) != Ring)
						continue;
					FVector P = Wanted + FVector(X * Step, Y * Step, 0);
					P.X = FMath::GridSnap(P.X, Unit * 0.5f);
					P.Y = FMath::GridSnap(P.Y, Unit * 0.5f);
					P.Z = 0;
					if (P.X < Region.Min.X + Unit || P.X > Region.Max.X - Unit || P.Y < Region.Min.Y + Unit || P.Y > Region.Max.Y - Unit ||
						Out.Occupied.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(120).IsInsideOrOn(P); }) ||
						Out.DoorApproaches.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(120).IsInsideOrOn(P); }) ||
						InnerBarriers.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(40).IsInsideOrOn(P); }) ||
						Out.Apron.ExpandBy(200).IsInsideOrOn(P + FVector(0, 0, 10)) ||
						PlacedSubjects.ContainsByPredicate([&](const FVector& Other) { return FVector::DistSquared2D(P, Other) < FMath::Square(bInsideBoundary ? 200.f : 220.f); }))
						continue;
					if (bInsideBoundary)
					{
						// 추가 적끼리는 광역에 모이되 원본 목표/시민/소품의 220cm 여유는 유지한다.
						if (BoundarySubjects.ContainsByPredicate([&](const FVector& Other) { return FVector::DistSquared2D(P, Other) < FMath::Square(220.f); }))
							continue;
						// 외곽 담장과 대문 앞 공간도 비운다. 새 적 때문에 외곽/관문 위치를 다시 만들지 않는다.
						if (!IsInsideMissionPerimeter(P, Out.Perimeter) || Out.OuterApron.ExpandBy(200).IsInsideOrOn(P + FVector(0, 0, 10)))
							continue;
						bool bNearWall = false;
						for (int32 Wall = 0; Wall < Out.Perimeter.Num(); ++Wall)
						{
							if (FMath::PointDistToSegment(P, Out.Perimeter[Wall], Out.Perimeter[(Wall + 1) % Out.Perimeter.Num()]) < 120)
								bNearWall = true;
						}
						if (bNearWall)
							continue;
					}
					P.Z = Subject.YardOffset.Z;
					Out.Subjects[Index] = P;
					PlacedSubjects.Add(P);
					Found = true;
				}
			}
		}
		return Found;
	};
	for (int32 Index = 0; Index < Subjects.Num(); ++Index)
	{
		if (Subjects[Index].bExpandBoundary && !PlaceSubject(Index, false))
			return false;
	}
	BoundarySubjects = PlacedSubjects;

	TSet<FIntPoint> Cells;
	auto AddRect = [&](const FBox& B)
	{
		for (int32 X = FMath::FloorToInt(B.Min.X / Unit); X < FMath::CeilToInt(B.Max.X / Unit); ++X)
		{
			for (int32 Y = FMath::FloorToInt(B.Min.Y / Unit); Y < FMath::CeilToInt(B.Max.Y / Unit); ++Y)
				Cells.Add(FIntPoint(X, Y));
		}
	};
	auto Connect = [&](const FVector& P)
	{
		const FVector Bend(P.X, Out.Yard.Y, 0);
		AddRect(FlatBox(Out.Yard, Bend, Unit));
		AddRect(FlatBox(Bend, P, Unit));
	};
	for (const FBox& Box : Out.Occupied)
	{
		AddRect(Box.ExpandBy(Unit));
		Connect(Box.GetCenter());
	}
	for (const FBox& Approach : Out.DoorApproaches)
		AddRect(Approach.ExpandBy(50));
	FBox InnerEnvelope(ForceInit);
	for (const FVector& P : Out.InnerWall)
		InnerEnvelope += P;
	AddRect(InnerEnvelope.ExpandBy(2 * Unit));
	for (int32 Index = 0; Index < Subjects.Num(); ++Index)
	{
		if (!Subjects[Index].bExpandBoundary)
			continue;
		const FVector& P = Out.Subjects[Index];
		AddRect(FlatBox(P, P, Unit));
		Connect(P);
	}
	// 꼭짓점 하나만 맞닿는 셀은 한 칸으로 연결한다. 외곽 추적의 모호한 교차점을 남기지 않는다.
	for (int32 Pass = 0; Pass < 128; ++Pass)
	{
		TArray<FIntPoint> Sorted = Cells.Array();
		Sorted.Sort(PointLess);
		bool Changed = false;
		for (const auto& P : Sorted)
		{
			for (int32 Dy : {-1, 1})
			{
				if (Cells.Contains(P + FIntPoint(1, Dy)) && !Cells.Contains(P + FIntPoint(1, 0)) && !Cells.Contains(P + FIntPoint(0, Dy)))
				{
					Cells.Add(P + FIntPoint(1, 0));
					Changed = true;
				}
			}
		}
		if (!Changed)
			break;
	}
	FIntPoint Min(MAX_int32, MAX_int32), Max(MIN_int32, MIN_int32);
	for (const auto& P : Cells)
	{
		Min.X = FMath::Min(Min.X, P.X);
		Min.Y = FMath::Min(Min.Y, P.Y);
		Max.X = FMath::Max(Max.X, P.X);
		Max.Y = FMath::Max(Max.Y, P.Y);
	}
	// 셀 조합 내부의 작은 빈 구멍은 보행 마당으로 채운다. 별도 폐쇄 구역을 실수로 만들지 않는다.
	TSet<FIntPoint> Outside;
	TArray<FIntPoint> Queue = {Min - FIntPoint(1, 1)};
	Outside.Add(Queue[0]);
	const FIntPoint Neighbors[] = {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1)};
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const auto& D : Neighbors)
		{
			const FIntPoint P = Queue[Head] + D;
			if (P.X < Min.X - 1 || P.X > Max.X + 1 || P.Y < Min.Y - 1 || P.Y > Max.Y + 1 || Cells.Contains(P) || Outside.Contains(P))
				continue;
			Outside.Add(P);
			Queue.Add(P);
		}
	}
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			if (!Outside.Contains(FIntPoint(X, Y)))
				Cells.Add(FIntPoint(X, Y));
		}
	}
	TMap<FIntPoint, FIntPoint> Edges;
	auto Edge = [&](const FIntPoint& A, const FIntPoint& B)
	{
		if (Edges.Contains(A))
			return false;
		Edges.Add(A, B);
		return true;
	};
	for (const auto& P : Cells)
	{
		if ((!Cells.Contains(P + FIntPoint(0, -1)) && !Edge(P, P + FIntPoint(1, 0))) ||
			(!Cells.Contains(P + FIntPoint(1, 0)) && !Edge(P + FIntPoint(1, 0), P + FIntPoint(1, 1))) ||
			(!Cells.Contains(P + FIntPoint(0, 1)) && !Edge(P + FIntPoint(1, 1), P + FIntPoint(0, 1))) ||
			(!Cells.Contains(P + FIntPoint(-1, 0)) && !Edge(P + FIntPoint(0, 1), P)))
			return false;
	}
	TArray<FIntPoint> Starts;
	Edges.GetKeys(Starts);
	Starts.Sort(PointLess);
	if (Starts.IsEmpty())
		return false;
	TArray<FIntPoint> Outline;
	FIntPoint Current = Starts[0];
	do
	{
		Outline.Add(Current);
		const auto* Next = Edges.Find(Current);
		if (!Next || Outline.Num() > Edges.Num())
			return false;
		Current = *Next;
	} while (Current != Starts[0]);
	if (Outline.Num() != Edges.Num())
		return false;
	for (int32 I = 0; I < Outline.Num(); ++I)
	{
		const FIntPoint A = Outline[I] - Outline[(I + Outline.Num() - 1) % Outline.Num()];
		const FIntPoint B = Outline[(I + 1) % Outline.Num()] - Outline[I];
		if (A != B)
			Out.Perimeter.Add(FVector(Outline[I].X * Unit, Outline[I].Y * Unit, 0));
	}
	// 외곽에서 33cm 담장 두께를 빼도 예약 구역이 온전히 남아야 한다.
	for (int32 Wall = 0; Wall < Out.Perimeter.Num(); ++Wall)
	{
		const FBox Barrier = FlatBox(Out.Perimeter[Wall], Out.Perimeter[(Wall + 1) % Out.Perimeter.Num()], 33);
		if (Out.DoorApproaches.ContainsByPredicate([&](const FBox& Approach) { return OverlapsXY(Barrier, Approach); }))
			return false;
	}
	float Best = TNumericLimits<float>::Max();
	for (int32 Side = 0; Side < Out.Perimeter.Num(); ++Side)
	{
		const FVector A = Out.Perimeter[Side], B = Out.Perimeter[(Side + 1) % Out.Perimeter.Num()];
		const FVector D = (B - A).GetSafeNormal();
		const FVector Inward(-D.Y, D.X, 0);
		// 주동 전면의 앞마당에서 중문으로 접근하고 측면 골목도 연결한다. 화재로 개구를 잠그지 않는다.
		if (FVector::DotProduct(Inward, Out.Inward) < 0.99)
			continue;
		const int32 Count = FMath::RoundToInt((FVector::Distance(A, B) - Unit) / Unit);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Gate = A + D * ((I + 1) * Unit);
			const FBox Apron = MakeApron(Gate, Inward, ApronDepth, Walk * 0.5f + Extra);
			bool Blocked = false;
			for (int32 J = 0; J < Out.Perimeter.Num(); ++J)
			{
				if (OverlapsXY(Apron, FlatBox(Out.Perimeter[J], Out.Perimeter[(J + 1) % Out.Perimeter.Num()], 33)))
					Blocked = true;
			}
			const float Score = FVector::Distance(Gate, Out.Gate - Out.Inward * 600) * 2 +
				FVector::Distance(Gate, FVector(-1770, -700, 0)) * 0.15f;
			if (!Blocked && Score < Best)
			{
				Best = Score;
				Out.OuterGateSide = Side;
				Out.OuterGateIndex = I;
				Out.OuterGate = Gate;
				Out.OuterInward = Inward;
				Out.OuterApron = Apron;
			}
		}
	}
	Out.Bounds = FBox(FVector(Min.X * Unit, Min.Y * Unit, -10), FVector((Max.X + 1) * Unit, (Max.Y + 1) * Unit, 800));
	if (Best == TNumericLimits<float>::Max() || Out.Perimeter.Num() < 4)
		return false;
	for (int32 Index = 0; Index < Subjects.Num(); ++Index)
	{
		if (!Subjects[Index].bExpandBoundary && !PlaceSubject(Index, true))
			return false;
	}

	// 기존 외곽·관문·일반 무리를 모두 확정한 뒤 요청된 대상만 재배치한다. ID나 등급으로 분기하지 않는다.
	for (int32 Index = 0; Index < Subjects.Num(); ++Index)
	{
		const auto& Subject = Subjects[Index];
		const float Radius = Subject.EncounterClearance;
		if (Radius <= 0)
			continue;
		const FVector Wanted = Out.Yard + Across * Subject.EncounterYardOffset.X + Front * Subject.EncounterYardOffset.Y;
		float BestScore = TNumericLimits<float>::Max();
		FVector BestPoint;
		// 성긴 후보에 빈 자리가 없을 때만 촘촘히 찾는다. 기존 성공 시드의 위치와 교전 여유는 바꾸지 않는다.
		for (const float Step : {Unit * 0.5f, Unit / 6})
		{
			for (float X = Region.Min.X + Unit; X <= Region.Max.X - Unit; X += Step)
			{
				for (float Y = Region.Min.Y + Unit; Y <= Region.Max.Y - Unit; Y += Step)
				{
					const FVector P(X, Y, 0);
					if (!IsInsideMissionPerimeter(P, Out.Perimeter) ||
						Out.Occupied.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(Radius).IsInsideOrOn(P); }) ||
						Out.DoorApproaches.ContainsByPredicate([&](const FBox& B) { return B.ExpandBy(Radius).IsInsideOrOn(P); }) ||
						Out.Apron.ExpandBy(Radius).IsInsideOrOn(P + FVector(0, 0, 10)) ||
						Out.OuterApron.ExpandBy(Radius).IsInsideOrOn(P + FVector(0, 0, 10)))
						continue;
					bool bBlocked = false;
					for (int32 Wall = 0; Wall < Out.Perimeter.Num(); ++Wall)
					{
						bBlocked |= FMath::PointDistToSegment(P, Out.Perimeter[Wall], Out.Perimeter[(Wall + 1) % Out.Perimeter.Num()]) < Radius + 33;
					}
					for (int32 Wall = 1; Wall < Out.InnerWall.Num(); ++Wall)
					{
						bBlocked |= FMath::PointDistToSegment(P, Out.InnerWall[Wall - 1], Out.InnerWall[Wall]) < Radius + 33;
					}
					for (int32 Other = 0; Other < Subjects.Num(); ++Other)
					{
						bBlocked |= Other != Index && FVector::DistSquared2D(P, Out.Subjects[Other]) < FMath::Square(Radius + 200);
					}
					const float Score = FVector::DistSquared2D(P, Wanted);
					if (!bBlocked && Score < BestScore)
					{
						BestScore = Score;
						BestPoint = P;
					}
				}
			}
			if (BestScore != TNumericLimits<float>::Max())
				break;
		}
		if (BestScore == TNumericLimits<float>::Max())
			return false;
		BestPoint.Z = Subject.YardOffset.Z;
		Out.Subjects[Index] = BestPoint;
	}
	return true;
}
