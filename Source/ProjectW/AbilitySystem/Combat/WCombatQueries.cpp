// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCombatQueries.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

bool WCombatQueries::IsLivingHostile(const AActor* Source, const AActor* Target)
{
	const auto* Health = IsValid(Target) ? Target->FindComponentByClass<UWHealthComponent>() : nullptr;
	return Health && !Health->IsDead() && UWCombatTeamComponent::AreHostile(Source, Target);
}

bool WCombatQueries::HasClearPath(const AActor* Source, const FVector& End, const AActor* Target)
{
	if (!IsValid(Source) || !Source->GetWorld() || End.ContainsNaN())
		return false;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WSkillSight), false, Source);
	FHitResult Hit;
	if (!Target)
	{
		// 위치 조준은 Pawn이 가리지 않는다. 그 뒤의 벽까지 질의해 벽 너머 배치를 막는다.
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		return !Source->GetWorld()->LineTraceSingleByObjectType(Hit, Source->GetActorLocation(), End, Objects, Params);
	}
	// 벽 너머 공격을 차단한다. 대상 자신이 첫 차단체인 경우는 유효한 시야다.
	return !Source->GetWorld()->LineTraceSingleByChannel(Hit, Source->GetActorLocation(), End, ECC_Visibility, Params) || Hit.GetActor() == Target;
}
