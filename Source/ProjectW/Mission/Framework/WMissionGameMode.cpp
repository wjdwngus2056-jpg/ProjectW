// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WMissionGameMode.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RandomStream.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Misc/PackageName.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/FireStation/Training/WTrainingDefinition.h"
#include "ProjectW/Mission/Cinematics/WMissionSequenceComponent.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"
#include "ProjectW/Mission/Data/WMissionDefinition.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Placement/WMissionSeedLayout.h"
#include "ProjectW/Mission/Travel/WMissionResultTransfer.h"
#include "ProjectW/UI/Mission/WMissionLoopHUD.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "UObject/ConstructorHelpers.h"

AWMissionGameMode::AWMissionGameMode()
{
	GameStateClass = AWMissionGameState::StaticClass();
	SequencePlayer = CreateDefaultSubobject<UWMissionSequenceComponent>(TEXT("MissionSequencePlayer"));
	// 테스트용 임시 UI의 기본값이다. BP 등에서 지정한 교체 HUD는 InitGame에서 유지한다.
	HUDClass = AWMissionLoopHUD::StaticClass();
	static ConstructorHelpers::FObjectFinder<UDataTable> Table(TEXT("/Game/Mission/Data/DT_MissionDefinition"));
	MissionDataTable = Table.Object;
	FireStationLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/L_Prototype_FireStation.L_Prototype_FireStation")));
}

void AWMissionGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// 잘못된 상태 클래스도 오류 결과를 담을 원본은 필요하므로 검증 실패를 기록하고 대체한다.
	bInvalidStateClass = !GameStateClass || !GameStateClass->IsChildOf(AWMissionGameState::StaticClass());
	if (bInvalidStateClass) GameStateClass = AWMissionGameState::StaticClass();
	// 미지정·생성 불가일 때만 임시 UI로 복구한다. 유효한 교체 HUD는 같은 도메인 API를 사용한다.
	if (!HUDClass || HUDClass->HasAnyClassFlags(CLASS_Abstract))
	{
		HUDClass = AWMissionLoopHUD::StaticClass();
	}
	RequestedMissionId = UGameplayStatics::ParseOption(Options, TEXT("MissionId"));

	if (UGameplayStatics::HasOption(Options, TEXT("MissionSeed")))
	{
		RequestedPlacementSeed = UGameplayStatics::ParseOption(Options, TEXT("MissionSeed"));
	}
}

void AWMissionGameMode::StartPlay()
{
	// 플레이가 열리기 전에 설정을 판정한다. 실패한 시도는 BeginPlay 후에도 입력을 잠근다.
	InitializeMission();
	Super::StartPlay();
	// Actor 초기화 이후 현재 플레이어의 공통 사망 알림을 구독한다. 전투 객체는 미션 결과를 모른다.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Player = It->Get() ? It->Get()->GetPawn() : nullptr;
		// 초기 장착을 읽은 뒤 연출·보상 선택 전부터 기본형과 써클 구성을 고정한다.
		if (auto* Skills = Player ? Player->FindComponentByClass<UWSkillComponent>() : nullptr)
			Skills->LockLoadout();
		if (auto* Health = Player ? Player->FindComponentByClass<UWHealthComponent>() : nullptr)
		{
			const TWeakObjectPtr<APawn> WeakPlayer(Player);
			Health->OnDied.AddWeakLambda(this, [this, WeakPlayer]() { HandlePlayerDeath(WeakPlayer); });
			if (Health->IsDead()) HandlePlayerDeath(WeakPlayer);
		}
	}
	TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);

	if (GetGameState<AWMissionGameState>()->HasResult())
		StopMissionGameplay();
	else if (PendingLayout.IsValid())
	{
		// BeginPlay의 초기 화재/기하 등록 후 첫 틱부터 검사한다. 시작 대기 중 연소·AI·입력을 닫는다.
		StopMissionGameplay();
		PlacementDeadline = FPlatformTime::Seconds() + 20.0;
		GetWorldTimerManager().SetTimer(PlacementNavigationTimer, this, &ThisClass::PollPlacementNavigation, 0.1f, true);
	}
	else
		BeginEntrySequence();
}

void AWMissionGameMode::InitializeMission()
{
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	check(State);
	// 같은 월드의 중복 시작 요청이 새 시도 ID나 이전 확정 결과를 덮어쓰지 않게 한다.
	if (State->AttemptId.IsValid()) return;
	State->AttemptId = FGuid::NewGuid();
	if (UGameInstance* Instance = GetGameInstance()) Instance->GetSubsystem<UWMissionResultTransfer>()->Clear();
	// 초기화 실패도 결과 확정 경로를 사용하여 오류 표시와 복귀 요청을 유지한다.
	auto Fail = [this](const TCHAR* Message) { FinalizeResult(false, FText::FromString(Message)); };
	if (bInvalidStateClass) { Fail(TEXT("미션 GameState 설정이 올바르지 않습니다.")); return; }
	// URL에서 넘어온 문자열은 이름으로 등록하기 전에 길이와 문자를 제한한다.
	if (RequestedMissionId.IsEmpty() || RequestedMissionId.Len() > 64)
	{
		Fail(TEXT("MissionId가 없습니다. 소방군 거점에서 미션을 선택해 출동하세요.")); return;
	}
	for (TCHAR Character : RequestedMissionId)
	{
		if (!FChar::IsAlnum(Character) && Character != TEXT('_'))
		{
			Fail(TEXT("MissionId 형식이 올바르지 않습니다.")); return;
		}
	}
	State->MissionId = FName(*RequestedMissionId);
	if (!MissionDataTable || MissionDataTable->GetRowStruct() != FWMissionDefinition::StaticStruct())
	{
		Fail(TEXT("미션 정의 테이블이 올바르지 않습니다.")); return;
	}
	const FWMissionDefinition* Definition = MissionDataTable->FindRow<FWMissionDefinition>(State->MissionId, TEXT("Mission initialization"), false);
	if (!Definition || Definition->MissionLevel.IsNull() || Definition->RequiredObjectiveIds.IsEmpty())
	{
		Fail(TEXT("MissionId 또는 목표 정의를 찾을 수 없습니다.")); return;
	}
	if (UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) != Definition->MissionLevel.ToSoftObjectPath().GetLongPackageName())
	{
		Fail(TEXT("미션 정의의 목적지와 현재 맵이 다릅니다.")); return;
	}
	// 정의와 배치를 먼저 모두 검증한다. 잘못된 설정에서는 일부 대상도 활성화하지 않는다.
	TSet<FName> ExpectedIds;
	for (FName Id : Definition->RequiredObjectiveIds)
	{
		if (Id.IsNone() || ExpectedIds.Contains(Id))
		{
			Fail(TEXT("필수 목표 ID가 비었거나 중복되었습니다.")); return;
		}
		ExpectedIds.Add(Id);
	}

	if (!Definition->SeedLayoutId.IsNone() && !ApplySeededPlacement(*Definition))
	{
		Fail(TEXT("미션 배치를 준비하지 못했습니다."));
		return;
	}

	if (!PendingLayout.IsValid())
		RegisterMissionObjectives(*Definition);
}

void AWMissionGameMode::RegisterMissionObjectives(const FWMissionDefinition& DefinitionValue)
{
	const FWMissionDefinition* Definition = &DefinitionValue;
	bGrantDevelopmentItems = Definition->bGrantDevelopmentItems;
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	const TSet<FName> ExpectedIds(Definition->RequiredObjectiveIds);
	auto Fail = [this](const TCHAR* Message) { FinalizeResult(false, FText::FromString(Message)); };

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UWMissionObjectiveComponent*> Objectives(*It);
		for (UWMissionObjectiveComponent* Objective : Objectives)
		{
			const FName Id = Objective->GetObjectiveId();
			if (!ExpectedIds.Contains(Id) || RegisteredObjectives.Contains(Id))
			{
				Fail(TEXT("등록할 목표의 ID가 정의와 다르거나 중복되었습니다.")); return;
			}
			RegisteredObjectives.Add(Id, Objective);
		}
	}
	if (RegisteredObjectives.Num() != ExpectedIds.Num())
	{
		Fail(TEXT("필수 목표의 배치가 누락되었습니다.")); return;
	}
	// 선행 목표 누락/중복/순환은 진행 불가 설정이므로 일부 적만 열기 전에 전체를 거부한다.
	TSet<FName> Visiting, Validated;
	TFunction<bool(FName)> ValidateDependencies = [&](FName Id)
	{
		if (Validated.Contains(Id))
			return true;

		if (Visiting.Contains(Id))
			return false;

		Visiting.Add(Id);
		TSet<FName> Unique;
		for (FName Required : RegisteredObjectives[Id]->PrerequisiteObjectiveIds)
		{
			if (!ExpectedIds.Contains(Required) || Unique.Contains(Required) || !ValidateDependencies(Required))
				return false;

			Unique.Add(Required);
		}
		Visiting.Remove(Id);
		Validated.Add(Id);
		return true;
	};
	for (FName Id : ExpectedIds)
	{
		if (!ValidateDependencies(Id))
		{
			Fail(TEXT("선행 목표가 누락·중복되었거나 순환합니다."));
			return;
		}
	}
	// 탈출 지점도 정의와 배치를 함께 고정한다. 잘못된 지점/누락으로 성공이 열리지 않게 한다.
	for (TActorIterator<AWMissionExtractionPoint> It(GetWorld()); It; ++It)
	{
		if (Definition->ExtractionPointId.IsNone() || It->ExtractionId != Definition->ExtractionPointId ||
			RegisteredExtraction.IsValid() || !FMath::IsFinite(It->InteractionDistance) || It->InteractionDistance <= 0)
		{
			Fail(TEXT("탈출 지점 ID·배치·거리가 올바르지 않습니다."));
			return;
		}
		RegisteredExtraction = *It;
	}
	if (!RegisteredExtraction.IsValid())
	{
		Fail(TEXT("지정 탈출 지점이 배치되지 않았습니다."));
		return;
	}
	// 합류 연결은 임무 시작에 고정한다. 전투 목표나 일반 완료 수량으로 NPC를 지급할 수 없다.
	RegisteredRecruitment.Empty();
	const auto* NpcTable = GetDefault<UWTrainingSettings>()->NpcTable.LoadSynchronous();
	TSet<FName> UniqueNpcs;
	for (const auto& Link : Definition->RescueNpcByObjective)
	{
		const auto* Objective = RegisteredObjectives.Find(Link.Key);
		auto* Rescue = Objective && Objective->IsValid() ? Cast<AWRescueTarget>((*Objective)->GetOwner()) : nullptr;
		const auto* Npc = NpcTable && NpcTable->GetRowStruct() == FWTrainingNpcDefinition::StaticStruct() ?
			NpcTable->FindRow<FWTrainingNpcDefinition>(Link.Value, TEXT("Mission recruitment"), false) : nullptr;
		if (!Rescue || !Npc || Npc->NpcId != Link.Value || UniqueNpcs.Contains(Link.Value))
		{
			UE_LOG(LogWProgression, Error, TEXT("Recruitment requires unique registered rescue objectives and valid NPC definitions"));
			FinalizeResult(false, WTrainingText(TEXT("Mission.InvalidRecruitment")));
			return;
		}
		Rescue->SetRecruitmentName(Npc->DisplayName);
		UniqueNpcs.Add(Link.Value);
		RegisteredRecruitment.Add(Link.Key, Link.Value);
	}
	RegisteredExtractionId = Definition->ExtractionPointId;
	EntrySequence = Definition->EntrySequence;
	ReturnSequence = Definition->ReturnSequence;
	if (Definition->SuccessCurrencyReward < 0)
	{
		Fail(TEXT("성공 재화 보상 정의가 음수입니다."));
		return;
	}
	SuccessCurrencyReward = Definition->SuccessCurrencyReward;

	for (const auto& Entry : RegisteredObjectives)
		Entry.Value->BeginAttempt(State->AttemptId);

	State->RequiredObjectives = ExpectedIds.Num();
	State->NotifyStateChanged();
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Prepared Mission=%s Attempt=%s Progress=0/%d"),
		*State->MissionId.ToString(), *State->AttemptId.ToString(), State->RequiredObjectives);
}

bool AWMissionGameMode::ApplySeededPlacement(const FWMissionDefinition& Definition)
{
	int32 Seed = 0;
	if (RequestedPlacementSeed.IsSet())
	{
		// 재현용 시드는 잘못된 값을 자동 보정하지 않는다.
		const TCHAR* SeedText = *RequestedPlacementSeed.GetValue();
		TCHAR* End = nullptr;
		const int64 ParsedSeed = FCString::Strtoi64(SeedText, &End, 10);
		if (End == SeedText || *End != 0 || ParsedSeed < MIN_int32 || ParsedSeed > MAX_int32)
		{
			UE_LOG(LogTemp, Error, TEXT("MissionLayout Invalid MissionSeed=%s"), *RequestedPlacementSeed.GetValue());
			return false;
		}

		Seed = static_cast<int32>(ParsedSeed);
	}
	else
	{
		FRandomStream Stream;
		Stream.GenerateNewSeed();
		Seed = Stream.GetInitialSeed();
	}

	AWMissionSeedLayout* Layout = nullptr;
	for (TActorIterator<AWMissionSeedLayout> It(GetWorld()); It; ++It)
	{
		if (It->GetLayoutId() == Definition.SeedLayoutId)
		{
			if (Layout)
			{
				UE_LOG(LogTemp, Error, TEXT("MissionLayout Duplicate Layout=%s"), *Definition.SeedLayoutId.ToString());
				return false;
			}

			Layout = *It;
		}
	}

	if (!Layout)
	{
		UE_LOG(LogTemp, Error, TEXT("MissionLayout Missing Layout=%s"), *Definition.SeedLayoutId.ToString());
		return false;
	}

	// 탈출은 기존 정의/Actor를 유지한다. 진입 위치만 기하 준비 후 레이아웃에서 확정할 수 있다.
	const AWMissionExtractionPoint* Extraction = nullptr;
	for (TActorIterator<AWMissionExtractionPoint> It(GetWorld()); It; ++It)
	{
		if (It->ExtractionId == Definition.ExtractionPointId)
		{
			Extraction = *It;
			break;
		}
	}

	if (!Extraction)
	{
		UE_LOG(LogTemp, Error, TEXT("MissionLayout Missing extraction Layout=%s"), *Definition.SeedLayoutId.ToString());
		return false;
	}

	if (!Layout->TryApply(Seed, Extraction))
		return false;

	PendingLayout = Layout;
	return true;
}

void AWMissionGameMode::PollPlacementNavigation()
{
	const auto* State = GetGameState<AWMissionGameState>();
	if (!State || State->HasResult() || State->Phase != EWMissionPhase::Preparing)
	{
		GetWorldTimerManager().ClearTimer(PlacementNavigationTimer);
		PendingLayout.Reset();
		return;
	}

	auto Fail = [this]()
	{
		GetWorldTimerManager().ClearTimer(PlacementNavigationTimer);
		PendingLayout.Reset();
		FinalizeResult(false, NSLOCTEXT("Mission", "PlacementNavigationFailed",
			"미션 구역의 이동 경로를 준비하지 못했습니다. 소방군 거점으로 복귀해 주세요."));
	};
	auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!PendingLayout.IsValid() || !Navigation || FPlatformTime::Seconds() >= PlacementDeadline)
	{
		UE_LOG(LogTemp, Error, TEXT("MissionLayout Navigation preparation failed or timed out"));
		Fail();
		return;
	}

	if (!bPlacementBuildRequested)
	{
		// 장식도 실제 충돌을 만들므로 PCG 완료 후 전체 시작 빌드를 요청한다.
		if (!PendingLayout->IsGeometryReady())
			return;
		// 전체 현장 한 번의 시작 빌드다. AsyncLoad 잠금은 임의로 풀지 않고 엔진 등록 완료를 기다린다.
		if (Navigation->IsNavigationBuildingLocked())
			return;
		Navigation->Build();
		bPlacementBuildRequested = true;
		return;
	}
	// 빌드 직후 남은 dirty modifier까지 반영한 뒤 경로를 검증한다. 저장 NavMesh를 근거로 시작하지 않는다.
	if (UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))
		return;
	// Pawn은 월드 시작 때 이미 생성됐다. 연출/입력/AI/초회 보상 전에 현재 지형의 도착점으로 한 번 맞춘다.
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (!PendingLayout->PreparePlayerArrival(PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr))
	{
		UE_LOG(LogTemp, Error, TEXT("MissionLayout could not prepare a collision-safe player arrival"));
		Fail();
		return;
	}
	if (!PendingLayout->ValidateAppliedNavigation())
	{
		Fail();
		return;
	}

	GetWorldTimerManager().ClearTimer(PlacementNavigationTimer);
	PendingLayout.Reset();
	const auto* Definition = MissionDataTable->FindRow<FWMissionDefinition>(State->MissionId, TEXT("Placement ready"), false);
	if (!Definition)
	{
		Fail();
		return;
	}
	RegisterMissionObjectives(*Definition);
	if (!State->HasResult())
		BeginEntrySequence();
}

void AWMissionGameMode::BeginEntrySequence()
{
	auto* State = GetGameState<AWMissionGameState>();
	if (!State || State->Phase != EWMissionPhase::Preparing || State->HasResult())
		return;

	State->Phase = EWMissionPhase::EntrySequence;
	State->NotifyStateChanged();
	StopMissionGameplay();
	const FGuid Attempt = State->AttemptId;
	const auto Completion = FWMissionSequenceEnded::CreateWeakLambda(this, [this, Attempt]() { OpenMissionGameplay(Attempt); });
	if (!SequencePlayer->TryPlay(EntrySequence, Completion))
		OpenMissionGameplay(Attempt);
}

void AWMissionGameMode::OpenMissionGameplay(const FGuid& AttemptId)
{
	auto* State = GetGameState<AWMissionGameState>();
	if (!State || State->AttemptId != AttemptId || State->Phase != EWMissionPhase::EntrySequence || State->HasResult())
		return;

	// 먼저 단계를 전환하여 중복 콜백을 닫는다. 대기 적은 기존 선행 목표 검사에서 열린다.
	State->Phase = EWMissionPhase::InProgress;
	// 미션 한정 보유 상태는 Items에 맡긴다. 샘플 지급은 명시적인 미션 검증 설정으로 분리한다.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (auto* Inventory = It->FindComponentByClass<UWInventoryComponent>())
		{
			const auto* Pawn = Cast<APawn>(*It);
			Inventory->BeginMission(AttemptId, bGrantDevelopmentItems && Pawn && Pawn->IsPlayerControlled());
		}
	}
	State->NotifyStateChanged();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		// 구역 하나에 포함된 여러 가연성 부위를 같은 미션 수명으로 재개한다.
		TInlineComponentArray<UWStatusEffectComponent*> FireParts(*It);
		for (UWStatusEffectComponent* Fire : FireParts)
			Fire->SetSimulationEnabled(true);

		if (auto* Agent = Cast<AWAICharacter>(*It))
		{
			Agent->SetAgentEnabled(!Agent->bStartsDormant);
			continue;
		}
		if (auto* Health = It->FindComponentByClass<UWHealthComponent>())
			Health->SetDamageEnabled(true);

		if (auto* Skills = It->FindComponentByClass<UWSkillComponent>())
			Skills->SetSkillsEnabled(true);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
		{
			Pawn->EnableInput(PC);
			// 출동 장착 적용과 플레이 개방 후 초회 변주 기회를 만든다. 상태는 각 Pawn에 귀속한다.
			if (auto* Variants = Pawn->FindComponentByClass<UWMissionVariantComponent>())
				Variants->BeginMission(AttemptId, State->MissionId);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Started Attempt=%s"), *AttemptId.ToString());
}

bool AWMissionGameMode::CanAcceptObjectiveReport(const UWMissionObjectiveComponent* Source, const FGuid& AttemptId) const
{
	const AWMissionGameState* State = GetGameState<AWMissionGameState>();
	if (!State || State->Phase != EWMissionPhase::InProgress || !AttemptId.IsValid() || State->AttemptId != AttemptId ||
		!IsValid(Source) || Source->GetWorld() != GetWorld() || !IsValid(Source->GetOwner())) return false;
	// ID 일치만으로는 부족하다. 이 시도에 등록한 컴포넌트 자체와 완료 내역을 함께 확인한다.
	const TWeakObjectPtr<UWMissionObjectiveComponent>* Registered = RegisteredObjectives.Find(Source->GetObjectiveId());
	for (FName Required : Source->PrerequisiteObjectiveIds)
	{
		if (!State->CompletedObjectiveIds.Contains(Required))
			return false;
	}
	return Registered && Registered->Get() == Source && !Source->IsCompleted() &&
		!State->CompletedObjectiveIds.Contains(Source->GetObjectiveId());
}

bool AWMissionGameMode::TryReportObjectiveCompleted(UWMissionObjectiveComponent* Source, const FGuid& AttemptId)
{
	if (!CanAcceptObjectiveReport(Source, AttemptId)) return false;
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	State->CompletedObjectiveIds.Add(Source->GetObjectiveId());
	// 완료는 진행만 바꾼다. 다른 필수 목표와 실제 탈출 수락을 여기서 결과 확정과 결합하지 않는다.
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Objective Attempt=%s Objective=%s Progress=%d/%d"),
		*AttemptId.ToString(), *Source->GetObjectiveId().ToString(), State->GetCompletedObjectives(), State->RequiredObjectives);
	if (State->AreRequiredObjectivesComplete())
	{
		State->Phase = EWMissionPhase::ExtractionAvailable;
		UE_LOG(LogTemp, Log, TEXT("MissionLoop ExtractionAvailable Attempt=%s"), *AttemptId.ToString());
	}
	State->NotifyStateChanged();
	return true;
}

bool AWMissionGameMode::CanExtract(const AWMissionExtractionPoint* Source, const APawn* Player) const
{
	const auto* State = GetGameState<AWMissionGameState>();
	const auto* PC = IsValid(Player) ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const auto* Health = IsValid(Player) ? Player->FindComponentByClass<UWHealthComponent>() : nullptr;
	if (!State || !State->IsExtractionAvailable() || State->HasResult() || !State->AreRequiredObjectivesComplete() ||
		!IsValid(Source) || RegisteredExtraction.Get() != Source || Source->ExtractionId != RegisteredExtractionId ||
		Source->GetWorld() != GetWorld() || !IsValid(Player) || Player->GetWorld() != GetWorld() ||
		!PC || PC->GetWorld() != GetWorld() || !PC->IsLocalController() || PC->GetPawn() != Player ||
		!Player->IsPlayerControlled() || !Health || Health->IsDead() ||
		!FMath::IsFinite(Source->InteractionDistance) || Source->InteractionDistance <= 0 ||
		FVector::DistSquared(Player->GetActorLocation(), Source->GetActorLocation()) > FMath::Square(Source->InteractionDistance))
		return false;

	// 후보 탐색과 별개로 벽 뒤 요청을 거부한다. 현재 플레이어 높이에서 탈출 지점까지 검사한다.
	FVector End = Source->GetActorLocation();
	End.Z = Player->GetActorLocation().Z;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MissionExtraction), false, Player);
	Query.AddIgnoredActor(Source);
	return !GetWorld()->LineTraceTestByChannel(Player->GetActorLocation(), End, ECC_Visibility, Query);
}

bool AWMissionGameMode::TryExtract(AWMissionExtractionPoint* Source, APawn* Player)
{
	if (!CanExtract(Source, Player))
		return false;

	if (!FinalizeResult(true, NSLOCTEXT("Mission", "Extracted", "필수 목표를 마치고 지정 지점에서 탈출했습니다."),
		Cast<APlayerController>(Player->GetController())))
		return false;

	UE_LOG(LogTemp, Log, TEXT("MissionLoop ExtractionAccepted Attempt=%s Point=%s"),
		*GetGameState<AWMissionGameState>()->AttemptId.ToString(), *Source->ExtractionId.ToString());
	BeginReturnSequence();
	return true;
}

bool AWMissionGameMode::CanFinishDevelopmentMission() const
{
	// 이전 HUD/BP/테스트 호출이 남아도 실제 탈출을 우회할 수 없다.
	return false;
}

bool AWMissionGameMode::TryFinishDevelopmentMission(APlayerController* Requester)
{
	return false;
}

bool AWMissionGameMode::GetRescuedNpcsForSuccess(const FWMissionResult& Result, TSet<FName>& NpcIds) const
{
	NpcIds.Empty();
	const auto* State = GetGameState<AWMissionGameState>();
	if (!State || !Result.bSucceeded || Result.AttemptId != State->GetAttemptId() ||
		Result.MissionId != State->GetMissionId() || Result.RequiredObjectives != State->GetRequiredObjectives() ||
		Result.CompletedObjectives != State->GetCompletedObjectives() || !State->AreRequiredObjectivesComplete() ||
		State->HasResult() || !State->IsExtractionAvailable())
		return false;
	for (const auto& Link : RegisteredRecruitment)
	{
		const auto* Entry = RegisteredObjectives.Find(Link.Key);
		const auto* Objective = Entry ? Entry->Get() : nullptr;
		if (!Objective || Objective->GetObjectiveId() != Link.Key || !Objective->IsCompleted() ||
			Objective->AttemptId != Result.AttemptId || !State->CompletedObjectiveIds.Contains(Link.Key) ||
			!Cast<AWRescueTarget>(Objective->GetOwner()))
			return false;
		NpcIds.Add(Link.Value);
	}
	return true;
}

bool AWMissionGameMode::FinalizeResult(bool bSucceeded, const FText& Message, APlayerController* RewardOwner)
{
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	if (!State || bFinalizingResult || State->bHasResult || (State->Phase != EWMissionPhase::Preparing &&
		State->Phase != EWMissionPhase::InProgress && State->Phase != EWMissionPhase::ExtractionAvailable))
		return false;

	// 저장 알림에서 재진입하더라도 같은 탈출의 결과·보상 확정을 중첩하지 않는다.
	TGuardValue<bool> FinalizeGuard(bFinalizingResult, true);
	FWMissionResult Result;
	Result.AttemptId = State->AttemptId;
	Result.MissionId = State->MissionId;
	Result.bSucceeded = bSucceeded;
	Result.CompletedObjectives = State->GetCompletedObjectives();
	Result.RequiredObjectives = State->RequiredObjectives;
	Result.Message = Message;
	if (bSucceeded)
	{
		// 유효한 탈출을 승인한 플레이어에게만 지급한다. 저장 실패 때는 탈출 대기를 유지해 재시도한다.
		ULocalPlayer* LocalPlayer = RewardOwner ? RewardOwner->GetLocalPlayer() : nullptr;
		auto* Progression = LocalPlayer ? LocalPlayer->GetSubsystem<UWPlayerProgression>() : nullptr;
		const auto* Inventory = RewardOwner && RewardOwner->GetPawn() ?
			RewardOwner->GetPawn()->FindComponentByClass<UWInventoryComponent>() : nullptr;
		const TMap<FName, int64> Materials = Inventory && Inventory->GetActiveAttempt() == Result.AttemptId ?
			Inventory->GetRecoveredMaterials() : TMap<FName, int64>();
		TSet<FName> RescuedNpcs;
		if (!GetRescuedNpcsForSuccess(Result, RescuedNpcs))
			return false;
		const auto RewardStatus = Progression && Inventory && Inventory->GetActiveAttempt() == Result.AttemptId ? Progression->TryRewardSuccess(Result, SuccessCurrencyReward, Result.CurrencyReward, Materials, RescuedNpcs) :
			EWProgressionResult::Unavailable;
		if (RewardStatus != EWProgressionResult::Accepted && RewardStatus != EWProgressionResult::AlreadyRewarded)
		{
			State->TravelError = FText::FromString(FString::Printf(TEXT("보상을 저장하지 못했습니다. 탈출을 다시 요청하세요. %s"),
				Progression ? *Progression->GetError() : TEXT("플레이어 진행 상태가 없습니다.")));
			State->NotifyStateChanged();
			return false;
		}
	}
	// 먼저 결과를 확정한 뒤 실행을 중단하여 중복 보고나 정리 중 재진입이 결과를 바꾸지 못하게 한다.
	State->Phase = bSucceeded ? EWMissionPhase::Succeeded : EWMissionPhase::Failed;
	State->bHasResult = true;
	State->Result = Result;
	State->TravelError = FText::GetEmpty();
	// 결과 통지 전에 미션 개체를 제거해 열린 메뉴와 다음 실행 후보에 장착 효과가 남지 않게 한다.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (auto* Inventory = It->FindComponentByClass<UWInventoryComponent>())
			Inventory->EndMission();
		if (auto* Variants = It->FindComponentByClass<UWMissionVariantComponent>())
			Variants->EndMission();
	}
	State->NotifyStateChanged();
	StopMissionGameplay();
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Result Attempt=%s Success=%d Progress=%d/%d Message=%s"),
		*State->AttemptId.ToString(), bSucceeded, State->GetCompletedObjectives(), State->RequiredObjectives, *Message.ToString());
	return true;
}

void AWMissionGameMode::StopMissionGameplay()
{
	// AI 예고·이미 발사된 투사체·피해 접수를 모두 닫아 결과 이후 전투 상태가 바뀌지 않게 한다.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (auto* Health = It->FindComponentByClass<UWHealthComponent>())
			Health->SetDamageEnabled(false);

		if (auto* Skills = It->FindComponentByClass<UWSkillComponent>())
			Skills->SetSkillsEnabled(false);

		// 결과/연출 동안 확산·연소·환경 진압도 함께 정지한다. 다음 출동은 새 월드에서 초기화한다.
		TInlineComponentArray<UWStatusEffectComponent*> FireParts(*It);
		for (UWStatusEffectComponent* Fire : FireParts)
			Fire->SetSimulationEnabled(false);

		if (auto* Emitter = It->FindComponentByClass<UWFireEmitterComponent>())
			Emitter->SetEmissionEnabled(false);

		if (auto* Agent = Cast<AWAICharacter>(*It))
			Agent->SetAgentEnabled(false);
	}
	for (TActorIterator<AWBoltProjectile> It(GetWorld()); It; ++It)
		It->Destroy();

	// 캐릭터 입력과 스킬만 닫는다. 초기화 실패와 정상 결과 모두 HUD의 복귀 입력은 살아 있어야 한다.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		if (!Controller) continue;
		if (APawn* Pawn = Controller->GetPawn())
		{
			if (UPawnMovementComponent* Movement = Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
			if (UWSkillComponent* Skills = Pawn->FindComponentByClass<UWSkillComponent>()) Skills->SetSkillsEnabled(false);
			Pawn->DisableInput(Controller);
		}
	}
}

void AWMissionGameMode::HandlePlayerDeath(TWeakObjectPtr<APawn> Player)
{
	APawn* Pawn = Player.Get();
	const auto* Health = Pawn ? Pawn->FindComponentByClass<UWHealthComponent>() : nullptr;
	const auto* State = GetGameState<AWMissionGameState>();
	// 이전/다른 월드 또는 NPC의 사망이 현재 시도의 실패를 결정하지 못하게 한다.
	if (!IsValid(Pawn) || Pawn->GetWorld() != GetWorld() || !Pawn->IsPlayerControlled() ||
		!Health || !Health->IsDead() || !State ||
		(State->GetPhase() != EWMissionPhase::InProgress && !State->IsExtractionAvailable()))
		return;
	FinalizeResult(false, NSLOCTEXT("Mission", "PlayerDied", "플레이어 사망으로 미션에 실패했습니다. 소방군 거점로 복귀해 새 시도로 출동할 수 있습니다."));
}

bool AWMissionGameMode::CanReturnToStation() const
{
	const AWMissionGameState* State = GetGameState<AWMissionGameState>();
	return State && State->bHasResult && (State->Phase == EWMissionPhase::Failed ||
		(State->Phase == EWMissionPhase::Succeeded && bReturnSequenceCompleted));
}

bool AWMissionGameMode::TryReturnToStation(APlayerController* Requester)
{
	if (!CanReturnToStation() || !IsValid(Requester) || Requester->GetWorld() != GetWorld() || !Requester->IsLocalController()) return false;
	return RequestStationTravel();
}

void AWMissionGameMode::BeginReturnSequence()
{
	auto* State = GetGameState<AWMissionGameState>();
	if (!State || State->Phase != EWMissionPhase::Succeeded || !State->HasResult() || bReturnSequenceCompleted)
		return;

	State->Phase = EWMissionPhase::ReturnSequence;
	State->NotifyStateChanged();
	const FGuid Attempt = State->AttemptId;
	const auto Completion = FWMissionSequenceEnded::CreateWeakLambda(this, [this, Attempt]() { FinishReturnSequence(Attempt); });
	if (!SequencePlayer->TryPlay(ReturnSequence, Completion))
		FinishReturnSequence(Attempt);
}

void AWMissionGameMode::FinishReturnSequence(const FGuid& AttemptId)
{
	auto* State = GetGameState<AWMissionGameState>();
	if (!State || State->AttemptId != AttemptId || State->Phase != EWMissionPhase::ReturnSequence || bReturnSequenceCompleted)
		return;

	// 완료·중단 뒤 한 번만 이동한다. 이동 실패 재요청도 연출을 다시 재생하지 않는다.
	bReturnSequenceCompleted = true;
	State->Phase = EWMissionPhase::Succeeded;
	State->NotifyStateChanged();
	RequestStationTravel();
}

bool AWMissionGameMode::RequestStationTravel()
{
	if (!CanReturnToStation())
		return false;

	// 실패의 수동 복귀와 성공 연출 후 자동 복귀가 같은 이동 잠금·오류 복구 경로를 사용한다.
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	if (FireStationLevel.IsNull() || !FPackageName::DoesPackageExist(FireStationLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		State->TravelError = NSLOCTEXT("Mission", "MissingStation", "소방군 거점 맵을 찾지 못했습니다. 맵 설정과 쿠킹을 확인하세요.");
		State->NotifyStateChanged();
		return false;
	}
	if (UGameInstance* Instance = GetGameInstance()) Instance->GetSubsystem<UWMissionResultTransfer>()->Store(State->Result);
	State->TravelError = FText::GetEmpty();
	// 실제 이동 전에 상태를 잠가 같은 프레임의 반복 입력을 거부한다.
	State->Phase = EWMissionPhase::Returning;
	State->NotifyStateChanged();
	UE_LOG(LogTemp, Log, TEXT("MissionLoop Returning Attempt=%s"), *State->AttemptId.ToString());
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, FireStationLevel, true);
	return true;
}

void AWMissionGameMode::HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
	if (World != GetWorld()) return;
	AWMissionGameState* State = GetGameState<AWMissionGameState>();
	if (!State || State->Phase != EWMissionPhase::Returning) return;
	// 확정 결과는 바꾸지 않고 이동 잠금과 전달 대기만 복구하여 같은 시도로 복귀를 재시도한다.
	State->Phase = State->Result.bSucceeded ? EWMissionPhase::Succeeded : EWMissionPhase::Failed;
	State->TravelError = FText::FromString(FString::Printf(TEXT("복귀 실패: %s. F로 다시 시도하세요."), *Error));
	if (UGameInstance* Instance = GetGameInstance()) Instance->GetSubsystem<UWMissionResultTransfer>()->Clear();
	State->NotifyStateChanged();
}

void AWMissionGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PlacementNavigationTimer);
	PendingLayout.Reset();
	SequencePlayer->CancelWithoutContinuation();

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (auto* Health = It->FindComponentByClass<UWHealthComponent>())
			Health->OnDied.RemoveAll(this);
	}
	// 월드별 GameMode 수명을 넘어 이전 시도의 콜백이 남지 않게 한다.
	if (GEngine) GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	Super::EndPlay(EndPlayReason);
}
