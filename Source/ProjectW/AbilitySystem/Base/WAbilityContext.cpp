// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WAbilityContext.h"

DEFINE_LOG_CATEGORY(LogWSkills);

bool FWAbilityAim::Normalize()
{
	if (AimDirection.ContainsNaN() || (bHasAimLocation && (AimLocation.ContainsNaN() || AimSurfaceNormal.ContainsNaN())))
	{
		return false;
	}

	AimDirection = AimDirection.GetSafeNormal();
	AimSurfaceNormal = bHasAimLocation ? AimSurfaceNormal.GetSafeNormal() : FVector::ZeroVector;
	return !AimDirection.ContainsNaN() && !AimDirection.IsNearlyZero();
}
