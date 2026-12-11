// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WFireStationGameMode.h"

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Math/RandomStream.h"
#include "Misc/PackageName.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Mission/Data/WMissionDefinition.h"
#include "ProjectW/Mission/Travel/WMissionResultTransfer.h"
#include "ProjectW/UI/Mission/WMissionLoopHUD.h"

AWFireStationGameMode::AWFireStationGameMode()
{
	HUDClass = AWMissionLoopHUD::StaticClass();
}

void AWFireStationGameMode::BeginPlay()
{
	Super::BeginPlay();
	GenerateMissionOffers();
	TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
	if (UGameInstance* Instance = GetGameInstance()) bHasLastResult = Instance->GetSubsystem<UWMissionResultTransfer>()->Consume(LastResult);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (auto* PC = It->Get(); PC && PC->GetLocalPlayer())
			PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>()->TrySettleMaterials();
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Station Ready PreviousResult=%d Attempt=%s"), bHasLastResult, *LastResult.AttemptId.ToString());
}

void AWFireStationGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine) GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	OnMissionBoardRequested.Clear();
	OnTrainingRequested.Clear();
	Super::EndPlay(EndPlayReason);
}

void AWFireStationGameMode::GenerateMissionOffers()
{
	MissionOffers.Reset();
	if (!IsValid(MissionDataTable) || MissionDataTable->GetRowStruct() != FWMissionDefinition::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("MissionBoard has no valid mission table"));
		return;
	}

	TArray<FWStationMissionOffer> Candidates;
	for (const FName Id : MissionDataTable->GetRowNames())
	{
		const FWMissionDefinition* Definition = FindMissionDefinition(Id);
		if (Definition && !Definition->MissionLevel.IsNull() &&
			FPackageName::DoesPackageExist(Definition->MissionLevel.ToSoftObjectPath().GetLongPackageName()))
		{
			auto& Destination = Definition->bAlwaysOffer ? MissionOffers : Candidates;
			Destination.Add({ Id, FText::FromName(Definition->DisplayName.IsNone() ? Id : Definition->DisplayName) });
		}
	}

	Candidates.Sort([](const FWStationMissionOffer& A, const FWStationMissionOffer& B)
	{
		return A.MissionId.LexicalLess(B.MissionId);
	});
	const int32 Count = FMath::Clamp(MissionOfferCount - MissionOffers.Num(), 0, Candidates.Num());
	if (Count < Candidates.Num())
	{
		// 앞에서부터 표본을 하나씩 확정한다. 선택한 행은 이후 추첨에 다시 들어가지 않는다.
		const FRandomStream Random(FMath::Rand());
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Candidates.Swap(Index, Random.RandRange(Index, Candidates.Num() - 1));
		}
		Candidates.SetNum(Count);
	}

	MissionOffers.Append(Candidates);
	UE_LOG(LogTemp, Log, TEXT("MissionBoard ready offers=%d"), MissionOffers.Num());
}

bool AWFireStationGameMode::CanOpenMissionBoard(const APlayerController* Requester) const
{
	return !bMissionTravelRequested && IsValid(Requester) && Requester->GetWorld() == GetWorld() && IsValid(Requester->GetPawn());
}

bool AWFireStationGameMode::RequestMissionBoard(APlayerController* Requester)
{
	if (!CanOpenMissionBoard(Requester))
	{
		return false;
	}

	// 실제 표시와 입력 모드는 현재 플레이어의 메뉴 연결자가 처리한다.
	OnMissionBoardRequested.Broadcast(Requester);
	return true;
}

void AWFireStationGameMode::HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
	if (World != GetWorld()) return;
	bMissionTravelRequested = false;
	TravelError = FText::FromString(FString::Printf(TEXT("출동 실패: %s. 다시 시도하세요."), *Error));
}

bool AWFireStationGameMode::SelectMission(FName MissionId)
{
	if (bMissionTravelRequested || !MissionOffers.ContainsByPredicate([MissionId](const FWStationMissionOffer& Offer)
	{
		return Offer.MissionId == MissionId;
	}))
	{
		return false;
	}

	const FWMissionDefinition* Mission = FindMissionDefinition(MissionId);
	if (!Mission || Mission->MissionLevel.IsNull())
	{
		return false;
	}

	SelectedMissionId = MissionId;
	TravelError = FText::GetEmpty();
	UE_LOG(LogTemp, Log, TEXT("미션 선택: %s"), *SelectedMissionId.ToString());

	return true;
}

bool AWFireStationGameMode::CanStartSelectedMission() const
{
	const FWMissionDefinition* Mission = GetSelectedMissionDefinition();
	if (bMissionTravelRequested || !Mission || Mission->MissionLevel.IsNull())
		return false;
	// 정산 저장을 재시도할 수 있도록 거점에 남긴다. UI 상태와 무관하게 출동 경계에서 검사한다.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		if (const auto* PC = It->Get(); PC && PC->GetLocalPlayer())
		{
			const auto* Profile = PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>();
			if (!Profile->IsReady() || Profile->HasPendingSettlement())
				return false;
		}
	return true;
}

bool AWFireStationGameMode::TryStartSelectedMission()
{
	const FWMissionDefinition* Mission = GetSelectedMissionDefinition();
	if (!CanStartSelectedMission())
	{
		return false;
	}
	if (!FPackageName::DoesPackageExist(Mission->MissionLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		TravelError = NSLOCTEXT("Mission", "MissingDestination", "출동할 맵이 없습니다. 맵 설정과 쿠킹을 확인하세요.");
		return false;
	}

	// 이동 후 생성되는 GameMode에도 선택한 미션을 전달한다.
	const FString Options = FString::Printf(TEXT("MissionId=%s"), *SelectedMissionId.ToString());
	bMissionTravelRequested = true;
	TravelError = FText::GetEmpty();
	UE_LOG(LogTemp, Log, TEXT("미션 출동 요청: %s -> %s"),
		*SelectedMissionId.ToString(), *Mission->MissionLevel.ToSoftObjectPath().ToString());

	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Mission->MissionLevel, true, Options);
	return true;
}

const FWMissionDefinition* AWFireStationGameMode::GetSelectedMissionDefinition() const
{
	return FindMissionDefinition(SelectedMissionId);
}

const FWMissionDefinition* AWFireStationGameMode::FindMissionDefinition(FName MissionId) const
{
	if (MissionId.IsNone() || !IsValid(MissionDataTable) || MissionDataTable->GetRowStruct() != FWMissionDefinition::StaticStruct())
	{
		return nullptr;
	}

	return MissionDataTable->FindRow<FWMissionDefinition>(
		MissionId, TEXT("Station mission definition"), false);
}

FText AWFireStationGameMode::GetSelectedMissionDisplayName() const
{
	const FWMissionDefinition* Mission = GetSelectedMissionDefinition();
	return Mission ? FText::FromName(Mission->DisplayName.IsNone() ? SelectedMissionId : Mission->DisplayName) : FText::GetEmpty();
}
