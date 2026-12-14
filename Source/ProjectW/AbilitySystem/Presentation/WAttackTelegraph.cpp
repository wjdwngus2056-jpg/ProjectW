// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAttackTelegraph.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"

#if ENABLE_DRAW_DEBUG
namespace
{
	TAutoConsoleVariable<int32> CVarWDebugAttackTelegraphs(
		TEXT("w.Combat.DebugAttackTelegraphs"), 0,
		TEXT("개발용 공격 범위 선 표시. 0=끄기(기본), 1=켜기. 최종 예고 아트와 별개다."), ECVF_Cheat);

	void DrawFootprint(UWorld* World, const FWAttackFootprint& Area, const FColor& Color)
	{
		const FVector Center = Area.Origin + FVector(0, 0, 6);
		// 매 프레임의 임시 선만 사용한다. 취소·종료 후 이전 실행의 지속 선이 남지 않는다.
		if (Area.Shape == EWAttackShape::Circle)
		{
			DrawDebugCircle(World, Center, Area.Extent.X, 64, Color, false, -1, 0, 4,
				FVector::ForwardVector, FVector::RightVector, false);
		}
		else if (Area.Shape == EWAttackShape::Box)
		{
			const FVector Corners[] = {
				FVector(-Area.Extent.X, -Area.Extent.Y, 0), FVector(Area.Extent.X, -Area.Extent.Y, 0),
				FVector(Area.Extent.X, Area.Extent.Y, 0), FVector(-Area.Extent.X, Area.Extent.Y, 0) };
			for (int32 Index = 0; Index < 4; ++Index)
			{
				DrawDebugLine(World, Center + Area.Rotation.RotateVector(Corners[Index]),
					Center + Area.Rotation.RotateVector(Corners[(Index + 1) % 4]), Color, false, -1, 0, 3);
			}
		}
		else if (Area.Shape == EWAttackShape::Sector)
		{
			FVector Previous = Center;
			for (int32 Index = 0; Index <= 24; ++Index)
			{
				const float Angle = FMath::Lerp(-Area.Extent.Y, Area.Extent.Y, Index / 24.f);
				const FVector Point = Center + (Area.Rotation + FRotator(0, Angle, 0)).Vector() * Area.Extent.X;
				DrawDebugLine(World, Previous, Point, Color, false, -1, 0, 3);
				Previous = Point;
			}
			DrawDebugLine(World, Previous, Center, Color, false, -1, 0, 3);
		}
		else
		{
			const FVector End = Center + Area.Rotation.Vector() * Area.Extent.X;
			DrawDebugLine(World, Center, End, Color, false, -1, 0, 3);
		}
	}
}
#endif

bool FWAttackFootprint::ContainsActorCenter(const FVector& Point) const
{
	if (Point.ContainsNaN())
	{
		return false;
	}

	const FVector Local = Rotation.UnrotateVector(Point - Origin);
	// 원형 표시와 구형 Overlap의 가장자리 차이를 피하려고 실제 판정도 동일 원기둥을 사용한다.
	if (Shape == EWAttackShape::Circle)
	{
		return FMath::Abs(Local.Z) <= Extent.Z && Local.SizeSquared2D() <= FMath::Square(Extent.X);
	}
	if (Shape == EWAttackShape::Box)
	{
		return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
	}
	if (Shape == EWAttackShape::Sector)
	{
		return FMath::Abs(Local.Z) <= Extent.Z && Local.SizeSquared2D() <= FMath::Square(Extent.X) &&
			(Local.SizeSquared2D() <= UE_KINDA_SMALL_NUMBER || Local.GetSafeNormal2D().X >= FMath::Cos(FMath::DegreesToRadians(Extent.Y)));
	}

	return FMath::PointDistToSegmentSquared(Local, FVector::ZeroVector, FVector(Extent.X, 0, 0)) <= FMath::Square(Extent.Y);
}

void WAttackTelegraphDebug::Draw(UWorld* World, const FWAttackTelegraph& Snapshot)
{
#if ENABLE_DRAW_DEBUG
	if (!World || CVarWDebugAttackTelegraphs.GetValueOnGameThread() == 0)
		return;
	const FColor Color = Snapshot.Phase == EWAttackPhase::Preparing ? FColor::Orange : FColor::Red;
	if (Snapshot.bUsesSubAreas)
	{
		for (const FWAttackFootprint& Area : Snapshot.SubAreas)
			DrawFootprint(World, Area, Color);
	}
	else
	{
		DrawFootprint(World, Snapshot.Footprint, Color);
	}
#endif
}
