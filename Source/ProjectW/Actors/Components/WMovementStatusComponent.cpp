// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMovementStatusComponent.h"
#include "WHealthComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

bool UWMovementStatusComponent::RefreshSlow(AActor* Source, FName EffectId, float Reduction, float Duration)
{
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	if (!IsValid(Source) || EffectId.IsNone() || !Health || !Health->CanReceiveSupport() ||
		!FMath::IsFinite(Reduction) || Reduction <= 0 || Reduction >= 1 ||
		!FMath::IsFinite(Duration) || Duration <= 0 || Duration > 60)
		return false;
	// 동일 출처와 효과는 강도를 곱하지 않고 만료 시각만 갱신한다.
	FSlow* Existing = Slows.FindByPredicate([&](const FSlow& Slow) { return Slow.Source == Source && Slow.Id == EffectId; });
	if (!Existing)
		Existing = &Slows.AddDefaulted_GetRef();
	*Existing = { Source, EffectId, 1 - Reduction, GetWorld()->GetTimeSeconds() + Duration };
	GetWorld()->GetTimerManager().SetTimer(ExpirationTimer, this, &ThisClass::Prune, 0.1f, true);
	return true;
}

float UWMovementStatusComponent::GetSpeedMultiplier() const
{
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	if (!Health || Health->IsDead() || !GetWorld())
		return 1;
	float Result = 1;
	const double Now = GetWorld()->GetTimeSeconds();
	for (const auto& Slow : Slows)
		if (Slow.Source.IsValid() && Now < Slow.Until)
			Result = FMath::Min(Result, Slow.Multiplier);
	return Result;
}

void UWMovementStatusComponent::Prune()
{
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	const double Now = GetWorld()->GetTimeSeconds();
	Slows.RemoveAll([&](const FSlow& Slow) { return !Health || Health->IsDead() || !Slow.Source.IsValid() || Now >= Slow.Until; });
	if (Slows.IsEmpty())
		GetWorld()->GetTimerManager().ClearTimer(ExpirationTimer);
}

void UWMovementStatusComponent::RemoveSource(const AActor* Source)
{
	Slows.RemoveAll([&](const FSlow& Slow) { return Slow.Source == Source; });
	Prune();
}

void UWMovementStatusComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorld()->GetTimerManager().ClearTimer(ExpirationTimer);
	Slows.Empty();
	Super::EndPlay(Reason);
}

float UWStatusCharacterMovement::GetMaxSpeed() const
{
	const auto* Status = GetOwner() ? GetOwner()->FindComponentByClass<UWMovementStatusComponent>() : nullptr;
	return Super::GetMaxSpeed() * (Status ? Status->GetSpeedMultiplier() : 1);
}
