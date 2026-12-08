// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCombatQueries.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

void WCombatQueries::GetSkillIgnoredActors(const AActor* Source, TArray<AActor*>& OutActors)
{
	OutActors.Reset();
	if (!IsValid(Source) || !Source->GetWorld())
	{
		return;
	}

	OutActors.Add(const_cast<AActor*>(Source));
	const auto* Team = Source->FindComponentByClass<UWCombatTeamComponent>();
	for (TActorIterator<APawn> It(Source->GetWorld()); Team && It; ++It)
	{
		const auto* OtherTeam = It->FindComponentByClass<UWCombatTeamComponent>();
		if (OtherTeam && OtherTeam->TeamId == Team->TeamId)
		{
			OutActors.AddUnique(*It);
		}
	}
}

bool WCombatQueries::HasClearSkillPath(const AActor* Source, const FVector& End, const AActor* Target)
{
	if (!IsValid(Source) || !Source->GetWorld() || End.ContainsNaN())
	{
		return false;
	}

	TArray<AActor*> Ignored;
	GetSkillIgnoredActors(Source, Ignored);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WSkillLaunchPath), false, Source);
	Params.AddIgnoredActors(Ignored);
	FHitResult Hit;
	return !Source->GetWorld()->LineTraceSingleByChannel(Hit, Source->GetActorLocation(), End,
		WCollisionChannels::SkillProjectile, Params, FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) ||
		Hit.GetActor() == Target;
}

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
