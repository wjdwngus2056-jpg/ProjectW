// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSpellVariantDefinition.h"

bool FWBoltHomingSettings::IsValid() const
{
	return !bEnabled || (FMath::IsFinite(AcquisitionRange) && AcquisitionRange > 0 &&
		FMath::IsFinite(HalfAngleDegrees) && HalfAngleDegrees >= 0 && HalfAngleDegrees <= 90 &&
		FMath::IsFinite(Acceleration) && Acceleration > 0);
}
