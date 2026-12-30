// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/Mission/Framework/WMissionGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Mission/Data/WMissionDefinition.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Travel/WMissionResultTransfer.h"
#include "UObject/UnrealType.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

namespace
{
	struct FMissionTestWorld
	{
		UWorld* World;
		UGameInstance* Instance;
		AWMissionGameMode* Mode;
		AWRescueTarget* Target = nullptr;
		AWPlayerCharacter* Player;
		APlayerController* Controller;
		AWMissionExtractionPoint* Extraction;
		AWCombatTarget* Boss = nullptr;
		FMissionTestWorld(const FString& MissionId = TEXT("Mission_LoopFixture"), int32 Targets = 1,
			bool bMissingTable = false, bool bWrongMap = false, bool bWithBoss = false, bool bWithLocalPlayer = false)
		{
			Instance = NewObject<UGameInstance>(GEngine);
			Instance->InitializeStandalone(FName(TEXT("MissionLoopTest")));
			World = Instance->GetWorld();
			if (bWithLocalPlayer)
			{
				// 저장 거래를 검사하는 경우에만 창 없이 LocalPlayer의 월드 소유 관계를 설정한다.
				auto* Context = Instance->GetWorldContext();
				Context->GameViewport = NewObject<UGameViewportClient>(GEngine);
				Context->GameViewport->Init(*Context, Instance, false);
			}
			FURL URL(nullptr, *FString::Printf(TEXT("?game=/Script/ProjectW.WMissionGameMode?MissionId=%s"), *MissionId), TRAVEL_Absolute);
			World->SetGameMode(URL);
			Mode = World->GetAuthGameMode<AWMissionGameMode>();
			UDataTable* Table = NewObject<UDataTable>(Mode);
			Table->RowStruct = FWMissionDefinition::StaticStruct();
			FWMissionDefinition Definition;
			if (bWithBoss)
				Definition.RequiredObjectiveIds.Add(TEXT("BossDeath"));
			Definition.MissionLevel = bWrongMap ? TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/Wrong.Wrong"))) : TSoftObjectPtr<UWorld>(World);
			// 실제 맵 보상 설정을 불러오지 않는 테스트 전용 임무 ID다.
			Table->AddRow(TEXT("Mission_LoopFixture"), Definition);
			FindFProperty<FObjectProperty>(Mode->GetClass(), TEXT("MissionDataTable"))->SetObjectPropertyValue_InContainer(Mode, bMissingTable ? nullptr : Table);
			// 기존 단위 검증 월드에서는 자동 맵 이동만 막고 실제 탈출 검증과 결과 확정을 사용한다.
			FindFProperty<FSoftObjectProperty>(Mode->GetClass(), TEXT("FireStationLevel"))->SetPropertyValue_InContainer(Mode,
				FSoftObjectPtr(FSoftObjectPath(TEXT("/Game/Level/MissingTestStation.MissingTestStation"))));
			Extraction = World->SpawnActor<AWMissionExtractionPoint>(FVector(-100, 0, 100), FRotator::ZeroRotator);
			for (int32 Index = 0; Index < Targets; ++Index) Target = World->SpawnActor<AWRescueTarget>(FVector(100, 0, 100), FRotator::ZeroRotator);
			if (bWithBoss)
			{
				World->CreateAISystem();
				UClass* BossClass = LoadClass<AWCombatTarget>(nullptr, TEXT("/Game/Actors/AI/FirstBoss/BP_FirstBoss.BP_FirstBoss_C"));
				Boss = World->SpawnActor<AWCombatTarget>(BossClass, FVector(500, 0, 100), FRotator::ZeroRotator);
				if (Boss)
				{
					Boss->FindComponentByClass<UWMissionObjectiveComponent>()->ObjectiveId = TEXT("BossDeath");
					Boss->FindComponentByClass<UWMissionObjectiveComponent>()->PrerequisiteObjectiveIds = { TEXT("RescueCitizen") };
				}
			}
			Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<AWPlayerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
			if (bWithLocalPlayer)
			{
				FString Error;
				if (auto* Local = Instance->CreateLocalPlayer(0, Error, false))
					Controller->SetPlayer(Local);
			}
			World->InitializeActorsForPlay(URL);
			// PlayerState 생성 이후 빙의하여 실제 플레이어 판별 조건을 충족한다.
			Controller->Possess(Player);
			World->BeginPlay();
		}
		~FMissionTestWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			Instance->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		AWMissionGameState* State() const { return World->GetGameState<AWMissionGameState>(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFirstBossMissionGateTest, "ProjectW.MissionLoop.FirstBossGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWFirstBossMissionGateTest::RunTest(const FString& Parameters)
{
	// 맵 자동 완주 대신 기존 등록·최초 사망·목표·탈출 API의 연결만 한 시도로 확인한다.
	FMissionTestWorld Scene(TEXT("Mission_LoopFixture"), 1, false, false, true);
	// UE 5.8.3은 NetDriver/LocalPlayer 없는 합성 Controller를 로컬로 추정하지 않는다. GameMode의 로컬 지정과 맞춘다.
	Scene.Controller->SetAsLocalPlayerController();
	if (!TestNotNull(TEXT("Configured boss blueprint"), Scene.Boss))
		return false;
	TestEqual(TEXT("Rescue and boss are both required"), Scene.State()->GetRequiredObjectives(), 2);
	TestFalse(TEXT("Exit is locked before required objectives"), Scene.Extraction->TryInteract(Scene.Player));
	TestTrue(TEXT("Registered rescue accepted"), Scene.Target->TryInteract(Scene.Player));
	TestEqual(TEXT("Rescue alone leaves boss outstanding"), Scene.State()->GetCompletedObjectives(), 1);
	TestFalse(TEXT("Rescue does not open escape"), Scene.State()->IsExtractionAvailable());
	// 바닥/매치 시작이 없는 단위 월드에서 다른 Pawn을 재시작하지 않고 목표 소유자의 실제 Tick만 진행한다.
	static_cast<AActor*>(Scene.Boss)->Tick(0.05f);
	TestTrue(TEXT("Boss opens through existing objective prerequisites"), Scene.Boss->IsAgentEnabled());
	UGameplayStatics::ApplyDamage(Scene.Boss, 10000, Scene.Controller, Scene.Player, nullptr);
	TestTrue(TEXT("Common health path kills boss"), Scene.Boss->FindComponentByClass<UWHealthComponent>()->IsDead());
	TestTrue(TEXT("Boss death reports its registered objective"), Scene.State()->IsObjectiveCompleted(TEXT("BossDeath")));
	TestTrue(TEXT("All required objectives open extraction"), Scene.State()->IsExtractionAvailable());
	TestFalse(TEXT("Death alone does not confirm success"), Scene.State()->HasResult());
	UGameplayStatics::ApplyDamage(Scene.Boss, 10000, Scene.Controller, Scene.Player, nullptr);
	TestEqual(TEXT("Duplicate death cannot advance twice"), Scene.State()->GetCompletedObjectives(), 2);
	Scene.Player->SetActorLocation(FVector(-1000, 0, 100));
	TestFalse(TEXT("Open exit still checks distance"), Scene.Extraction->TryInteract(Scene.Player));
	Scene.Player->SetActorLocation(FVector(0, 0, 100));
	TestTrue(TEXT("Requester retains the possessed player"), Scene.Player->GetController() == Scene.Controller && Scene.Controller->GetPawn() == Scene.Player);
	TestTrue(TEXT("Existing extraction conditions open at the registered exit"), Scene.Extraction->CanInteract(Scene.Player));
	// 영구 보상 저장을 소유하는 LocalPlayer 없는 단위 월드다. 성공 수락/거점 귀환은 사용자 플레이에서 확인한다.
	TestFalse(TEXT("Opening the exit does not auto-finalize success"), Scene.State()->HasResult());
	TestFalse(TEXT("Boss death disables boss attacks"), Scene.Boss->FindComponentByClass<UWSkillComponent>()->HasActiveAbility());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionResultTest, "ProjectW.MissionLoop.CompletionAndFreshAttempt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWMissionResultTest::RunTest(const FString& Parameters)
{
	// 실제 성공 보상 저장이 사용자의 진행도 파일에 닿지 않도록 테스트 프로필에서만 실행한다.
	if (!FPaths::ProjectUserDir().Contains(TEXT("MissionLoopValidation")))
	{
		AddError(TEXT("Use an isolated MissionLoopValidation UserDir for the extraction reward test."));
		return false;
	}
	FGuid Previous;
	for (int32 Attempt = 0; Attempt < 3; ++Attempt)
	{
		FMissionTestWorld TestWorld(TEXT("Mission_LoopFixture"), 1, false, false, false, true);
		if (!TestNotNull(TEXT("Local player owns the reward profile"), TestWorld.Controller->GetLocalPlayer()))
			return false;
		AWMissionGameState* State = TestWorld.State();
		if (!TestNotNull(TEXT("Mission GameState"), State)) return false;
		TestTrue(TEXT("Starts in progress"), State->GetPhase() == EWMissionPhase::InProgress);
		TestEqual(TEXT("New attempt has zero progress"), State->GetCompletedObjectives(), 0);
		TestFalse(TEXT("No previous result"), State->HasResult());
		TestTrue(TEXT("Fixture owns player state"), TestWorld.Player->IsPlayerControlled());
		TestTrue(TEXT("Fresh attempt ID"), State->GetAttemptId().IsValid() && State->GetAttemptId() != Previous);
		Previous = State->GetAttemptId();
		TestFalse(TEXT("Cannot return before completion"), TestWorld.Mode->TryReturnToStation(TestWorld.Controller));
		TestFalse(TEXT("Null interactor rejected"), TestWorld.Target->TryInteract(nullptr));
		TestWorld.Player->SetActorLocation(FVector(-1000, 0, 100));
		TestFalse(TEXT("Distant request rejected"), TestWorld.Target->TryInteract(TestWorld.Player));
		TestWorld.Player->SetActorLocation(FVector(0, 0, 100));
		AWRescueTarget* Rogue = TestWorld.World->SpawnActor<AWRescueTarget>();
		TestFalse(TEXT("Unregistered target rejected"), Rogue->TryInteract(TestWorld.Player));
		TestTrue(TEXT("Registered interaction completes"), TestWorld.Target->TryInteract(TestWorld.Player));
		// 기존 테스트도 마지막 목표와 지정 지점의 성공 수락을 따로 확인한다.
		TestTrue(TEXT("Citizen owns rescued state"), TestWorld.Target->IsRescued());
		TestFalse(TEXT("Rescue alone does not finalize result"), State->HasResult());
		TestTrue(TEXT("Required objectives open extraction"), State->IsExtractionAvailable());
		TestFalse(TEXT("Development finish cannot bypass extraction"), TestWorld.Mode->TryFinishDevelopmentMission(TestWorld.Controller));
		TestTrue(TEXT("Registered extraction requested separately"), TestWorld.Extraction->TryInteract(TestWorld.Player));
		const FWMissionResult Result = State->GetResult();
		TestTrue(TEXT("Success result fixed"), Result.bSucceeded && Result.AttemptId == Previous);
		TestEqual(TEXT("One completed target"), Result.CompletedObjectives, 1);
		for (int32 Duplicate = 0; Duplicate < 5; ++Duplicate) TestFalse(TEXT("Repeated report rejected"), TestWorld.Target->TryInteract(TestWorld.Player));
		TestEqual(TEXT("No duplicate progress"), State->GetCompletedObjectives(), 1);
		TestTrue(TEXT("Skills reject requests at result"), TestWorld.Player->FindComponentByClass<UWSkillComponent>()->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).Status == EWAbilityRequestStatus::Unavailable);
		TestTrue(TEXT("Return available"), TestWorld.Mode->CanReturnToStation());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionInitializationTest, "ProjectW.MissionLoop.InitializationErrors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWMissionInitializationTest::RunTest(const FString& Parameters)
{
	for (const FString& Id : { FString(), FString(TEXT("Unknown")), FString(TEXT("Bad-Id")), FString::ChrN(65, TEXT('A')) })
	{
		FMissionTestWorld TestWorld(Id);
		TestTrue(TEXT("Invalid option gives failure result"), TestWorld.State()->HasResult() && !TestWorld.State()->GetResult().bSucceeded);
		TestFalse(TEXT("Invalid option blocks objective"), TestWorld.Target->TryInteract(TestWorld.Player));
		TestTrue(TEXT("Invalid option allows return"), TestWorld.Mode->CanReturnToStation());
		TestFalse(TEXT("Error message provided"), TestWorld.State()->GetResult().Message.IsEmpty());
	}
	for (int32 Configuration = 0; Configuration < 4; ++Configuration)
	{
		FMissionTestWorld TestWorld(TEXT("Mission_LoopFixture"), Configuration == 0 ? 0 : Configuration == 1 ? 2 : 1, Configuration == 2, Configuration == 3);
		TestTrue(TEXT("Bad setup fails without entering progress"), TestWorld.State()->GetPhase() == EWMissionPhase::Failed);
		TestTrue(TEXT("Bad setup allows return"), TestWorld.Mode->CanReturnToStation());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionTransferTest, "ProjectW.MissionLoop.ResultTransferConsumedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWMissionTransferTest::RunTest(const FString& Parameters)
{
	UWMissionResultTransfer* Transfer = NewObject<UWMissionResultTransfer>(NewObject<UGameInstance>());
	FWMissionResult Result;
	Result.AttemptId = FGuid::NewGuid();
	Result.MissionId = TEXT("Mission_LoopFixture");
	Result.bSucceeded = true;
	Transfer->Store(Result);
	FWMissionResult Received;
	TestTrue(TEXT("Can consume once"), Transfer->Consume(Received));
	TestTrue(TEXT("Attempt preserved"), Received.AttemptId == Result.AttemptId);
	TestFalse(TEXT("Second consumption rejected"), Transfer->Consume(Received));
	Transfer->Store(Result);
	Transfer->Clear();
	TestFalse(TEXT("Abandoned transfer cleared"), Transfer->Consume(Received));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWStationMissionBoardTest, "ProjectW.MissionLoop.BoardOffers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWStationMissionBoardTest::RunTest(const FString& Parameters)
{
	for (const int32 Available : { 0, 2, 3, 6 })
	{
		// 빈 테스트 월드에서도 실제 거점 GameMode의 한 방문 초기화를 사용한다.
		auto* Instance = NewObject<UGameInstance>(GEngine);
		Instance->InitializeStandalone();
		UWorld* World = Instance->GetWorld();
		ON_SCOPE_EXIT
		{
			World->EndPlay(EEndPlayReason::Quit);
			Instance->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		};

		FURL URL;
		URL.AddOption(TEXT("game=/Script/ProjectW.WFireStationGameMode"));
		World->SetGameMode(URL);
		auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
		if (!TestNotNull(TEXT("Station GameMode"), Station))
		{
			return false;
		}

		auto* Table = NewObject<UDataTable>(Station);
		Table->RowStruct = FWMissionDefinition::StaticStruct();
		Table->AddRow(TEXT("NoDestination"), FWMissionDefinition());
		FWMissionDefinition Definition;
		Definition.DisplayName = TEXT("Board test destination");
		Definition.MissionLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Level/L_UI_Test.L_UI_Test")));
		for (int32 Index = 0; Index < Available; ++Index)
		{
			Table->AddRow(FName(*FString::Printf(TEXT("Offer_%d"), Index)), Definition);
		}
		FindFProperty<FObjectProperty>(Station->GetClass(), TEXT("MissionDataTable"))->SetObjectPropertyValue_InContainer(Station, Table);
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();

		const auto& Offers = Station->GetMissionOffers();
		TestEqual(TEXT("Offer count is the smaller of three and the valid mission count"), Offers.Num(), FMath::Min(3, Available));
		TSet<FName> Ids;
		for (const FWStationMissionOffer& Offer : Offers)
		{
			Ids.Add(Offer.MissionId);
			TestTrue(TEXT("Offer has a defined destination"), Offer.MissionId != TEXT("NoDestination"));
		}
		TestEqual(TEXT("Offers never repeat an ID"), Ids.Num(), Offers.Num());
		TestFalse(TEXT("Opening a station requires an explicit choice before departure"), Station->CanStartSelectedMission());
		TestFalse(TEXT("Unlisted mission cannot be chosen"), Station->SelectMission(TEXT("NoDestination")));
		if (!Offers.IsEmpty())
		{
			TestTrue(TEXT("An offered row can be selected"), Station->SelectMission(Offers.Last().MissionId));
			TestFalse(TEXT("Invalid choice cannot replace a valid selection"), Station->SelectMission(TEXT("MissingRow")));
			TestEqual(TEXT("One confirmed mission ID is retained"), Station->GetSelectedMissionId(), Offers.Last().MissionId);
			TestTrue(TEXT("Departure is enabled after choosing"), Station->CanStartSelectedMission());
		}
	}
	return true;
}
#endif
