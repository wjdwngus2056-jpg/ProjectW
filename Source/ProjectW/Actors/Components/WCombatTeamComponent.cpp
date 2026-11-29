// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCombatTeamComponent.h"
#include "GameFramework/Actor.h"

UWCombatTeamComponent::UWCombatTeamComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UWCombatTeamComponent::AreHostile(const AActor* Source, const AActor* Target)
{
	if (!IsValid(Source) || !IsValid(Target) || Source == Target || Source->GetWorld() != Target->GetWorld())
		return false;

	const auto* From = Source->FindComponentByClass<UWCombatTeamComponent>();
	const auto* To = Target->FindComponentByClass<UWCombatTeamComponent>();
	// 같은 팀은 프로필 오설정으로도 서로 공격할 수 없게 한다.
	return From && To && From->TeamId != To->TeamId && From->HostileTeamIds.Contains(To->TeamId);
}
