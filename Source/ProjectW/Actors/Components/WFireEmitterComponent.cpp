// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireEmitterComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

UWFireEmitterComponent::UWFireEmitterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UWFireEmitterComponent::SetEmissionEnabled(bool bEnabled)
{
	if (bEnabled != IsComponentTickEnabled())
		SpreadElapsed = 0;

	SetComponentTickEnabled(bEnabled);
}

void UWFireEmitterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const auto* Health = GetOwner() ? GetOwner()->FindComponentByClass<UWHealthComponent>() : nullptr;
	if (Health && Health->IsDead())
	{
		// 사망 알림과 AI 정리 사이에도 발화하지 않도록 현재 체력을 직접 재검증한다.
		SetEmissionEnabled(false);
		return;
	}

	WFirePropagation::TickSpread(GetOwner(), DeltaTime, SpreadElapsed, SpreadSettings, AdditionalIgnitionProbability);
}

void UWFireEmitterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetEmissionEnabled(false);
	Super::EndPlay(EndPlayReason);
}
