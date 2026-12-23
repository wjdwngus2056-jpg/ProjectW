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
#include "EngineUtils.h"
#include "ProjectW/Mission/Placement/WMissionSeedLayout.h"

void UWMissionVariantComponent::BeginMission(FGuid AttemptId, FName MissionId)
{
	if (Attempt == AttemptId || !AttemptId.IsValid())
		return;
	EndMission();
	Attempt = AttemptId;
	const auto* Settings = GetDefault<UWSpellVariantSettings>();
	Definitions = Settings->DefinitionTable.LoadSynchronous();
	Upgrades = Settings->UpgradeTable.LoadSynchronous();
	CurrentMission = MissionId;
	MissionStart = GetOwner()->GetActorLocation();
	SpawnOffer(false);
}

bool UWMissionVariantComponent::IsEligible(FName Id, bool bUpgrade) const
{
	const auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	if (!Skills)
		return false;
	if (bUpgrade)
	{
		const auto* Row = Upgrades && Upgrades->GetRowStruct() == FWSpellUpgradeDefinition::StaticStruct() ?
			Upgrades->FindRow<FWSpellUpgradeDefinition>(Id, TEXT("Upgrade"), false) : nullptr;
		return Row && Skills->CanApplyMissionUpgrade(*Row);
	}
	const auto* Row = FindDefinition(Id);
	return Row && Skills->CanApplyMissionVariant(*Row);
}

TArray<FName> UWMissionVariantComponent::GetCandidates() const
{
	return GetEligibleCandidates(bUpgradeReward);
}

TArray<FName> UWMissionVariantComponent::GetEligibleCandidates(bool bUpgrade) const
{
	// 화면에 넘길 때도 현재 장착/확정 관계를 재검사한다.
	const auto& Source = bUpgrade ? UpgradeCandidates : Candidates;
	return Source.FilterByPredicate([this, bUpgrade](FName Id) { return IsEligible(Id, bUpgrade); });
}

void UWMissionVariantComponent::SpawnOffer(bool bUpgrade)
{
	auto& OfferReward = bUpgrade ? UpgradeReward : Reward;
	auto& OfferCandidates = bUpgrade ? UpgradeCandidates : Candidates;
	if (OfferReward.IsValid())
		return;
	OfferCandidates.Empty();
	const auto* Settings = GetDefault<UWSpellVariantSettings>();
	const auto* Offers = bUpgrade ? Settings->UpgradeOfferTable.LoadSynchronous() : Settings->OfferTable.LoadSynchronous();
	if (!Definitions || Definitions->GetRowStruct() != FWSpellVariantDefinition::StaticStruct() ||
		!Offers || Offers->GetRowStruct() != FWSpellVariantOffer::StaticStruct())
	{
		UE_LOG(LogWSkills, Error, TEXT("MissionVariant invalid definition/offer tables"));
		return;
	}
	TArray<FName> Rows = Offers->GetRowNames();
	Rows.Sort(FNameLexicalLess());
	for (FName RowId : Rows)
	{
		const auto* Offer = Offers->FindRow<FWSpellVariantOffer>(RowId, TEXT("VariantOffer"));
		if (Offer->MissionId != CurrentMission)
			continue;
		// 미확정 다른 슬롯의 후속 후보도 정의 목록에 보존한다. 실제 표시/획득은 매번 재검증한다.
		OfferCandidates = Offer->Candidates;
		UClass* Class = Offer->PickupClass.LoadSynchronous();
		if (GetEligibleCandidates(bUpgrade).IsEmpty())
			return;
		if (!Class || Class->HasAnyClassFlags(CLASS_Abstract) || Offer->StartOffset.ContainsNaN())
		{
			UE_LOG(LogWSkills, Warning, TEXT("MissionVariant no equipped eligible base or invalid offer=%s"), *RowId.ToString());
			return;
		}
		auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		FNavLocation Point;
		const FVector Start = GetOwner()->GetActorLocation();
		FVector Desired = MissionStart + Offer->StartOffset;
		bool bAnchored = false;
		if (!Offer->PlacementAnchorId.IsNone())
		{
			// 좌표는 공간 소유자가 준비 때 고정한다. 공용 보상은 미션/전투 구역의 배치 규칙을 계산하지 않는다.
			for (TActorIterator<AWMissionSeedLayout> It(GetWorld()); It; ++It)
				if (It->FindFlowAnchor(Offer->PlacementAnchorId, Desired))
				{
					bAnchored = true;
					break;
				}
			if (!bAnchored)
				UE_LOG(LogWSkills, Warning, TEXT("MissionVariant anchor=%s unavailable; using StartOffset"), *Offer->PlacementAnchorId.ToString());
		}
		// 보상 자체는 보행을 막지 않는다. 준비 때 캡슐 여유를 확인한 기준점도 현재 완전 경로를 다시 검사한다.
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
		// 기준점은 실제 바닥 높이를 보유한다. NavMesh 셀의 높이 오차를 보상 외형에 다시 더하지 않는다.
		const FVector SpawnFloor = bAnchored ? Desired : Point.Location;
		OfferReward = GetWorld()->SpawnActor<AWSpellVariantPickup>(Class, SpawnFloor + FVector(0, 0, 40), FRotator::ZeroRotator, Params);
		UE_LOG(LogWSkills, Log, TEXT("MissionVariant offer=%s attempt=%s candidates=%d reward=%s location=%s"),
			*RowId.ToString(), *Attempt.ToString(), GetEligibleCandidates(bUpgrade).Num(), *GetNameSafe(OfferReward.Get()), *SpawnFloor.ToString());
		return;
	}
}

const FWSpellVariantDefinition* UWMissionVariantComponent::FindDefinition(FName Id) const
{
	return Definitions && Definitions->GetRowStruct() == FWSpellVariantDefinition::StaticStruct() ?
		Definitions->FindRow<FWSpellVariantDefinition>(Id, TEXT("Variant"), false) : nullptr;
}

bool UWMissionVariantComponent::CanInteract(const AWSpellVariantPickup* Source) const
{
	const auto* State = GetWorld()->GetGameState<AWMissionGameState>();
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	const bool bSourceUpgrade = Source && Source == UpgradeReward.Get();
	if (!IsValid(Source) || (Source != Reward.Get() && !bSourceUpgrade) || Source->IsActorBeingDestroyed() || bChoosing ||
		!State || State->GetAttemptId() != Attempt || State->HasResult() ||
		(State->GetPhase() != EWMissionPhase::InProgress && !State->IsExtractionAvailable()) ||
		!PC || !PC->IsLocalController() || PC->GetPawn() != Pawn || !Health || Health->IsDead() ||
		GetEligibleCandidates(bSourceUpgrade).IsEmpty() || FVector::DistSquared(GetOwner()->GetActorLocation(), Source->GetActorLocation()) > FMath::Square(300.0))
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
	// 메뉴 전환 때 이전 닫기 콜백이 새로운 보상 연결을 지우지 않게 먼저 닫는다.
	Close();
	bUpgradeReward = Source == UpgradeReward.Get();
	bOpen = true;
	OnChanged.Broadcast();
	return true;
}

AWSpellVariantPickup* UWMissionVariantComponent::GetOpenReward() const
{
	return bOpen ? (bUpgradeReward ? UpgradeReward.Get() : Reward.Get()) : nullptr;
}

void UWMissionVariantComponent::Close()
{
	if (bOpen)
	{
		bOpen = false;
		OnChanged.Broadcast();
	}
}

bool UWMissionVariantComponent::TryChoose(FGuid ExpectedReward, FName ChoiceId)
{
	auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	auto* Source = GetOpenReward();
	if (!Source || Source->GetRewardId() != ExpectedReward || !GetCandidates().Contains(ChoiceId) ||
		!CanInteract(Source) || !IsEligible(ChoiceId, bUpgradeReward) || !Skills)
	{
		UE_LOG(LogWSkills, Verbose, TEXT("MissionSpell reward rejected choice=%s attempt=%s"), *ChoiceId.ToString(), *Attempt.ToString());
		return false;
	}
	TGuardValue<bool> Guard(bChoosing, true);
	const bool bWasUpgrade = bUpgradeReward;
	const bool bApplied = bWasUpgrade ? Skills->ApplyMissionUpgrade(ChoiceId,
		*Upgrades->FindRow<FWSpellUpgradeDefinition>(ChoiceId, TEXT("Choose"))) :
		Skills->ApplyMissionVariant(*FindDefinition(ChoiceId), ChoiceId);
	if (!bApplied)
		return false;
	Close();
	// 슬롯 상태가 선택 영수증이다. 다른 슬롯이 남아 있으면 같은 Actor에서 다시 선택할 수 있다.
	if (GetEligibleCandidates(false).IsEmpty())
	{
		if (Reward.IsValid())
			Reward->Destroy();
		Reward.Reset();
	}
	// 먼저 선택한 슬롯의 강화를 받아도, 나중에 확정할 슬롯의 후속 기회를 남긴다.
	if (!Reward.IsValid() && GetEligibleCandidates(true).IsEmpty())
	{
		if (UpgradeReward.IsValid())
			UpgradeReward->Destroy();
		UpgradeReward.Reset();
	}
	if (!bWasUpgrade)
		SpawnOffer(true);
	return true;
}

bool UWMissionVariantComponent::GetDisplay(FName Id, FWSpellVariantDefinition& Out) const
{
	if (!IsEligible(Id, bUpgradeReward))
		return false;
	if (!bUpgradeReward)
	{
		Out = *FindDefinition(Id);
		return true;
	}
	const auto* Row = Upgrades->FindRow<FWSpellUpgradeDefinition>(Id, TEXT("Display"), false);
	// 후속 강화의 표시에도 원본 술법의 정체성을 전달한다. 선택 판정은 바꾸지 않는다.
	Out.BaseAbilityId = Row->BaseAbilityId;
	Out.DisplayName = Row->DisplayName;
	Out.Description = Row->Description;
	Out.TargetDisplayName = Row->TargetDisplayName;
	Out.EffectDescription = Row->EffectDescription;
	Out.InputDescription = Row->InputDescription;
	Out.Icon = Row->Icon;
	return true;
}

void UWMissionVariantComponent::EndMission()
{
	// 결과 확정/새 시도/월드 종료는 같은 정리 경로를 사용한다. 저장 장착과 쿨다운은 변경하지 않는다.
	Close();
	if (Reward.IsValid())
		Reward->Destroy();
	Reward.Reset();
	if (UpgradeReward.IsValid())
		UpgradeReward->Destroy();
	UpgradeReward.Reset();
	if (auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>())
		Skills->ClearMissionVariants();
	Candidates.Empty();
	UpgradeCandidates.Empty();
	Definitions = nullptr;
	Upgrades = nullptr;
	CurrentMission = NAME_None;
	bUpgradeReward = false;
	Attempt.Invalidate();
}

void UWMissionVariantComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	EndMission();
	OnChanged.Clear();
	Super::EndPlay(Reason);
}
