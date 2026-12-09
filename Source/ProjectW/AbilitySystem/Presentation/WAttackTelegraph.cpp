// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAttackTelegraph.h"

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

	return FMath::PointDistToSegmentSquared(Local, FVector::ZeroVector, FVector(Extent.X, 0, 0)) <= FMath::Square(Extent.Y);
}
