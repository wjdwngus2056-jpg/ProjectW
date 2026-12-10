// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionVariantComponent.h"
#include "ProjectW/Actors/WorldObjects/WSpellVariantPickup.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"

void UWMissionVariantComponent::BeginMission(FGuid AttemptId, FName MissionId)
{
	if (Attempt == AttemptId || !AttemptId.IsValid())
		return;
	EndMission();
	Attempt = AttemptId;
	const auto* Settings = GetDefault<UWSpellVariantSettings>();
	Definitions = Settings->DefinitionTable.LoadSynchronous();
	const auto* Offers = Settings->OfferTable.LoadSynchronous();
	auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	if (!Definitions || Definitions->GetRowStruct() != FWSpellVariantDefinition::StaticStruct() ||
		!Offers || Offers->GetRowStruct() != FWSpellVariantOffer::StaticStruct() || !Skills)
	{
		UE_LOG(LogWSkills, Error, TEXT("MissionVariant invalid definition/offer tables"));
		return;
	}
	TArray<FName> Rows = Offers->GetRowNames();
	Rows.Sort(FNameLexicalLess());
	for (FName RowId : Rows)
	{
		const auto* Offer = Offers->FindRow<FWSpellVariantOffer>(RowId, TEXT("VariantOffer"));
		if (Offer->MissionId != MissionId)
			continue;
		for (FName Id : Offer->Candidates)
		{
			const auto* Definition = FindDefinition(Id);
			if (Definition && Skills->CanApplyMissionVariant(*Definition))
				Candidates.AddUnique(Id);
		}
		UClass* Class = Offer->PickupClass.LoadSynchronous();
		if (Candidates.IsEmpty() || !Class || Class->HasAnyClassFlags(CLASS_Abstract) || Offer->StartOffset.ContainsNaN())
		{
			UE_LOG(LogWSkills, Warning, TEXT("MissionVariant no equipped eligible base or invalid offer=%s"), *RowId.ToString());
			return;
		}
		auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		FNavLocation Point;
		const FVector Start = GetOwner()->GetActorLocation();
		const FVector Desired = Start + Offer->StartOffset;
		// 출발 지점 가까운 통행 가능한 바닥만 사용한다. 특수 오브젝트가 벽 안에 생기지 않는다.
		if (!Nav || !Nav->ProjectPointToNavigation(Desired, Point, FVector(200, 200, 300)))
		{
			UE_LOG(LogWSkills, Error, TEXT("MissionVariant start reward has no navigation point"));
			return;
		}
		const auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Start, Point.Location, GetOwner());
		if (!Path || !Path->IsValid() || Path->IsPartial())
		{
			UE_LOG(LogWSkills, Error, TEXT("MissionVariant start reward is unreachable"));
			return;
		}
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Reward = GetWorld()->SpawnActor<AWSpellVariantPickup>(Class, Point.Location + FVector(0, 0, 40), FRotator::ZeroRotator, Params);
		UE_LOG(LogWSkills, Log, TEXT("MissionVariant offer=%s attempt=%s candidates=%d reward=%s location=%s"),
			*RowId.ToString(), *Attempt.ToString(), Candidates.Num(), *GetNameSafe(Reward.Get()), *Point.Location.ToString());
		return;
	}
}

const FWSpellVariantDefinition* UWMissionVariantComponent::FindDefinition(FName Id) const
{
	return Definitions ? Definitions->FindRow<FWSpellVariantDefinition>(Id, TEXT("Variant"), false) : nullptr;
}

bool UWMissionVariantComponent::CanInteract(const AWSpellVariantPickup* Source) const
{
	const auto* State = GetWorld()->GetGameState<AWMissionGameState>();
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	if (!IsValid(Source) || Source != Reward.Get() || Source->IsActorBeingDestroyed() || bChoosing || !SelectedVariant.IsNone() ||
		!State || State->GetAttemptId() != Attempt || State->HasResult() ||
		(State->GetPhase() != EWMissionPhase::InProgress && !State->IsExtractionAvailable()) ||
		!PC || !PC->IsLocalController() || PC->GetPawn() != Pawn || !Health || Health->IsDead() ||
		Candidates.IsEmpty() || FVector::DistSquared(GetOwner()->GetActorLocation(), Source->GetActorLocation()) > FMath::Square(300.0))
		return false;
	FVector End = Source->GetActorLocation();
	End.Z = GetOwner()->GetActorLocation().Z;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SpellVariantReward), false, GetOwner());
	Query.AddIgnoredActor(Source);
	return !GetWorld()->LineTraceTestByChannel(GetOwner()->GetActorLocation(), End, ECC_Visibility, Query);
}

bool UWMissionVariantComponent::Open(AWSpellVariantPickup* Source)
{
	if (!CanInteract(Source))
		return false;
	bOpen = true;
	OnChanged.Broadcast();
	return true;
}

AWSpellVariantPickup* UWMissionVariantComponent::GetOpenReward() const
{
	return bOpen ? Reward.Get() : nullptr;
}

void UWMissionVariantComponent::Close()
{
	if (bOpen)
	{
		bOpen = false;
		OnChanged.Broadcast();
	}
}

bool UWMissionVariantComponent::TryChoose(FGuid ExpectedReward, FName VariantId)
{
	const auto* Definition = FindDefinition(VariantId);
	auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	if (!bOpen || !Reward.IsValid() || Reward->GetRewardId() != ExpectedReward || !Candidates.Contains(VariantId) ||
		!CanInteract(Reward.Get()) || !Definition || !Skills)
		return false;
	TGuardValue<bool> Guard(bChoosing, true);
	if (!Skills->ApplyMissionVariant(*Definition))
		return false;
	SelectedVariant = VariantId;
	UE_LOG(LogWSkills, Log, TEXT("MissionVariant chosen=%s attempt=%s"), *VariantId.ToString(), *Attempt.ToString());
	Close();
	if (Reward.IsValid())
		Reward->Destroy();
	Reward.Reset();
	return true;
}

void UWMissionVariantComponent::EndMission()
{
	// 결과 확정/새 시도/월드 종료는 같은 정리 경로를 사용한다. 저장 장착과 쿨다운은 변경하지 않는다.
	Close();
	if (Reward.IsValid())
		Reward->Destroy();
	Reward.Reset();
	if (auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>())
		Skills->ClearMissionVariants();
	Candidates.Empty();
	Definitions = nullptr;
	SelectedVariant = NAME_None;
	Attempt.Invalidate();
}

void UWMissionVariantComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	EndMission();
	OnChanged.Clear();
	Super::EndPlay(Reason);
}
