// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMovementStatusComponent.h"
#include "WStatusEffectComponent.h"

float UWStatusCharacterMovement::GetMaxSpeed() const
{
	const auto* Status = GetOwner() ? GetOwner()->FindComponentByClass<UWStatusEffectComponent>() : nullptr;
	return Super::GetMaxSpeed() * (Status ? Status->GetSpeedMultiplier() : 1);
}
