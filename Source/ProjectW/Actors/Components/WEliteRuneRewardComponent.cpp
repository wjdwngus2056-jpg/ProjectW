// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WEliteRuneRewardComponent.h"
#include "WHealthComponent.h"
#include "ProjectW/Items/Crafting/WRuneCrafting.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"

void UWEliteRuneRewardComponent::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>())
		Health->OnDied.AddUObject(this, &ThisClass::OnDeath);
}

void UWEliteRuneRewardComponent::OnDeath()
{
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	if (bDeathHandled || !Health || !Health->IsDead())
		return;
	bDeathHandled = true;
	const auto* Mission = GetWorld()->GetGameState<AWMissionGameState>();
	if (!bElite || !Mission || Mission->HasResult() ||
		(Mission->GetPhase() != EWMissionPhase::InProgress && !Mission->IsExtractionAvailable()))
		return;
	FDataTableRowHandle EffectiveProfile = RewardProfile;
	// 미션/기존 출처가 모두 일치하는 명시적 연결만 교체한다. 다른 보상은 원래 데이터를 사용한다.
	const auto* Routes = GetDefault<UWRuneCraftingSettings>()->RewardRouteTable.LoadSynchronous();
	if (Routes && Routes->GetRowStruct() == FWRuneRewardRoute::StaticStruct())
		for (FName Id : Routes->GetRowNames())
		{
			const auto& Route = *Routes->FindRow<FWRuneRewardRoute>(Id, TEXT("Material reward route"));
			if (Route.MissionId == Mission->GetMissionId() && Route.SourceProfileId == RewardProfile.RowName)
			{
				EffectiveProfile = Route.Profile;
				break;
			}
		}
	const auto* Table = EffectiveProfile.DataTable.Get();
	const auto* Profile = Table && Table->GetRowStruct() == FWRuneDropProfile::StaticStruct() ?
		Table->FindRow<FWRuneDropProfile>(EffectiveProfile.RowName, TEXT("Elite reward"), false) : nullptr;
	if (!Profile || !Profile->PickupClass)
	{
		UE_LOG(LogWItems, Error, TEXT("Elite reward missing profile/class Owner=%s"), *GetNameSafe(GetOwner()));
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Player || !Nav)
		return;
	FVector Location;
	bool bFound = false;
	const FVector Origin = GetOwner()->GetActorLocation();
	// 시체 근처의 완전한 플레이어 경로를 우선하고, 좁은 지형에서는 플레이어 발밑으로 안전하게 대체한다.
	TArray<FVector> Points = { Origin, Origin + FVector(120, 0, 0), Origin + FVector(-120, 0, 0),
		Origin + FVector(0, 120, 0), Origin + FVector(0, -120, 0), Player->GetActorLocation() };
	for (const FVector& Point : Points)
	{
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Point, Projected, FVector(150, 150, 300)))
			continue;
		const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Player->GetActorLocation(), Projected.Location, Player);
		if (!Path || !Path->IsValid() || Path->IsPartial())
			continue;
		Location = Projected.Location + FVector(0, 0, 40);
		bFound = true;
		break;
	}
	if (!bFound)
	{
		UE_LOG(LogWItems, Error, TEXT("Elite reward has no reachable location Owner=%s"), *GetNameSafe(GetOwner()));
		return;
	}
	const FTransform Transform(Location);
	auto* Reward = GetWorld()->SpawnActorDeferred<AWRuneRewardPickup>(Profile->PickupClass, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Reward)
		return;
	const int32 Seed = bUseFixedSeed ? RewardSeed : static_cast<int32>(FGuid::NewGuid().A);
	if (!Reward->InitializeReward(*Profile, Mission->GetAttemptId(), Seed))
	{
		Reward->Destroy();
		return;
	}
	Reward->FinishSpawning(Transform);
	UE_LOG(LogWItems, Log, TEXT("Elite reward spawned Owner=%s Profile=%s Reachable=%s"), *GetNameSafe(GetOwner()),
		*RewardProfile.RowName.ToString(), *Location.ToString());
}

void UWEliteRuneRewardComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>())
		Health->OnDied.RemoveAll(this);
	Super::EndPlay(Reason);
}
