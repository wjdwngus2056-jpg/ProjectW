// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTrainingDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "WTrainingNpc.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/UI/Training/WTrainingWidget.h"
#include "Components/PanelWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/UnrealType.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Data/WMissionDefinition.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Systems/Progression/WProgressionSaveStore.h"

namespace
{
	const FName Trainer(TEXT("Npc.Trainer.Doyun"));
	const FName RescueI(TEXT("Training.Rescue.I"));
	const FName RescueII(TEXT("Training.Rescue.II"));
	const FName Supply(TEXT("Training.Supply"));

	/** 실제 맵 완주 대신 월드·LocalPlayer·등록 목표·저장 거래의 경계만 검사한다. */
	struct FNpcBoundaryWorld
	{
		UGameInstance* Instance;
		UWorld* World;
		APlayerController* PC;
		AWPlayerCharacter* Pawn;
		UWPlayerProgression* Profile;
		AWRescueTarget* Rescue = nullptr;
		AWMissionExtractionPoint* Exit = nullptr;
		AWTrainingNpc* Npc;

		FNpcBoundaryWorld(bool bMission, bool bFailSettlement = false, bool bRecruitment = true)
		{
			Instance = NewObject<UGameInstance>(GEngine);
			Instance->InitializeStandalone();
			World = Instance->GetWorld();
			// 엔진의 LocalPlayer는 ViewportClient로 GameInstance와 월드를 찾는다. 창 없이 이 소유 관계만 만든다.
			auto* Context = Instance->GetWorldContext();
			Context->GameViewport = NewObject<UGameViewportClient>(GEngine);
			Context->GameViewport->Init(*Context, Instance, false);
			FURL URL;
			URL.AddOption(bMission ? TEXT("game=/Script/ProjectW.WMissionGameMode") : TEXT("game=/Script/ProjectW.WFireStationGameMode"));
			// 실제 테스트 레벨의 시작 보상 설정과 독립된 합류 경계 검사 임무다.
			URL.AddOption(TEXT("MissionId=Mission_NpcBoundary"));
			World->SetGameMode(URL);
			auto* Table = NewObject<UDataTable>(World->GetAuthGameMode());
			Table->RowStruct = FWMissionDefinition::StaticStruct();
			FWMissionDefinition Definition;
			Definition.MissionLevel = World;
			Definition.SuccessCurrencyReward = 100;
			Definition.bGrantDevelopmentItems = false;
			if (bRecruitment)
				Definition.RescueNpcByObjective.Add(TEXT("RescueCitizen"), Trainer);
			Table->AddRow(TEXT("Mission_NpcBoundary"), Definition);
			FindFProperty<FObjectProperty>(World->GetAuthGameMode()->GetClass(), TEXT("MissionDataTable"))->
				SetObjectPropertyValue_InContainer(World->GetAuthGameMode(), Table);
			if (bMission)
			{
				// 결과 승인 뒤 실제 맵 이동만 막는다. 구조·탈출·보상 판정은 그대로 사용한다.
				FindFProperty<FSoftObjectProperty>(World->GetAuthGameMode()->GetClass(), TEXT("FireStationLevel"))->
					SetPropertyValue_InContainer(World->GetAuthGameMode(), FSoftObjectPtr(FSoftObjectPath(TEXT("/Game/Level/MissingNpcTestStation.MissingNpcTestStation"))));
				Rescue = World->SpawnActor<AWRescueTarget>(FVector(100, 0, 100), FRotator::ZeroRotator);
				Exit = World->SpawnActor<AWMissionExtractionPoint>(FVector(-100, 0, 100), FRotator::ZeroRotator);
			}
			Npc = World->SpawnActor<AWTrainingNpc>(FVector(80, 0, 100), FRotator::ZeroRotator);
			Npc->NpcId = Trainer;
			PC = World->SpawnActor<APlayerController>(LoadClass<APlayerController>(nullptr,
				TEXT("/Game/Core/Framework/PlayerController/BP_WPlayerController.BP_WPlayerController_C")));
			Pawn = World->SpawnActor<AWPlayerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
			FString Error;
			auto* Local = Instance->CreateLocalPlayer(0, Error, false);
			PC->SetPlayer(Local);
			Profile = Local->GetSubsystem<UWPlayerProgression>();
			World->InitializeActorsForPlay(URL);
			PC->Possess(Pawn);
			FWProgressionSaveStore::bFailSavesForTests = bFailSettlement;
			World->BeginPlay();
			FWProgressionSaveStore::bFailSavesForTests = false;
		}

		~FNpcBoundaryWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			Instance->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	bool WriteLegacy(const FString& Slot, int32 Schema, const FWProgressionState& State)
	{
		auto* Save = NewObject<UWProgressionSaveGame>();
		Save->SchemaVersion = Schema;
		Save->Revision = 7;
		Save->State = State;
		TArray<uint8> Payload, Bytes;
		if (!UGameplayStatics::SaveGameToMemory(Save, Payload))
			return false;
		FMemoryWriter Writer(Bytes);
		uint32 Magic = 0x57505247, CRC = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
		int32 Version = 1, Size = Payload.Num();
		Writer << Magic << Version << Size << CRC;
		Writer.Serialize(Payload.GetData(), Size);
		return UGameplayStatics::SaveDataToSlot(Bytes, Slot + TEXT("_1"), 0);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWNpcGrowthBoundaries, "ProjectW.NPCGrowth.Boundaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWNpcGrowthBoundaries::RunTest(const FString& Parameters)
{
	// 사용자 저장과 분리한 전용 실행에서만 LocalPlayer 저장 슬롯을 만든다.
	FString UserDir;
	if (!FParse::Param(FCommandLine::Get(), TEXT("NpcGrowthValidation")) ||
		!FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir) || !UserDir.Contains(TEXT("NPCGrowthValidation")))
	{
		AddError(TEXT("전용 -UserDir 및 -NpcGrowthValidation 인자가 필요합니다."));
		return false;
	}
	ON_SCOPE_EXIT { FWProgressionSaveStore::bFailSavesForTests = false; };
	AddExpectedError(TEXT("Progression commit rejected"), EAutomationExpectedErrorFlags::Contains, 0);
	FString Error;
	FWProgressionState Seed;
	Seed.Currency = 200;
	Seed.LearnedNodes.Add(TEXT("Retired.Rescue"));
	Seed.RuneMaterials.Add(TEXT("Material.RawWaterStone"), 2);
	FWCircleLoadoutRules Loadout;
	TestTrue(TEXT("Existing basic/circle definitions"), Loadout.InitializeBasics(GetDefault<UWItemSettings>()->CircleTable.LoadSynchronous(),
		GetDefault<UWLoadoutSettings>()->HotbarTable.LoadSynchronous(), GetDefault<UWLoadoutSettings>()->BasicSkillTable.LoadSynchronous(), Error));
	Loadout.MigrateBasics(Seed);
	FWRuneCraftingRules Crafting;
	if (!TestTrue(TEXT("Saved crafting definitions"), Crafting.Initialize(Error)))
		return false;
	TestEqual(TEXT("Legacy permanent rune fixture"), Crafting.Craft(Seed, TEXT("Craft.WaterPressure")), EWProgressionResult::Accepted);
	const auto RuneId = Seed.PermanentRunes.CreateConstIterator().Key();
	const FGuid OldAttempt = FGuid::NewGuid();
	FWProgressionRewardReceipt OldReceipt;
	OldReceipt.MissionId = TEXT("OldMission");
	OldReceipt.BaseAmount = OldReceipt.GrantedAmount = 100;
	OldReceipt.bMaterialsSettled = true;
	Seed.RewardReceipts.Add(OldAttempt, OldReceipt);
	for (int32 Schema = 1; Schema <= 3; ++Schema)
	{
		const FString Slot = FString::Printf(TEXT("NpcGrowthLegacy%d"), Schema);
		TestTrue(TEXT("Write legacy envelope"), WriteLegacy(Slot, Schema, Seed));
		FWProgressionState Loaded;
		int64 Revision = 0;
		TestTrue(TEXT("Schemas 1-3 remain readable"), FWProgressionSaveStore::Load(Slot, Loaded, Revision, Error));
		TestTrue(TEXT("Legacy currency/rune/material/receipt preserved"), Loaded.Currency == 200 &&
			Loaded.PermanentRunes.Contains(RuneId) && Loaded.RuneMaterials.FindRef(TEXT("Material.RawWaterStone")) == 1 &&
			Loaded.RewardReceipts.Contains(OldAttempt) && Loaded.RecruitedNpcIds.IsEmpty());
	}
	// 매 실행 새 전용 UserDir을 사용하는 스크립트와 짝을 이룬다.
	TestTrue(TEXT("Seed legacy LocalPlayer bank"), WriteLegacy(TEXT("PlayerProgression_0"), 3, Seed));
	FGuid AbortedAttempt, FailedAttempt;
	{
		FNpcBoundaryWorld Scene(true);
		AbortedAttempt = Scene.World->GetGameState<AWMissionGameState>()->GetAttemptId();
		TestTrue(TEXT("Aborted attempt completed designated rescue"), Scene.Rescue->TryInteract(Scene.Pawn));
		TestFalse(TEXT("Abort cannot persist an unconfirmed candidate"), Scene.Profile->HasPendingSettlement());
	}
	{
		FNpcBoundaryWorld Scene(true);
		FailedAttempt = Scene.World->GetGameState<AWMissionGameState>()->GetAttemptId();
		TestTrue(TEXT("Failure attempt completed designated rescue"), Scene.Rescue->TryInteract(Scene.Pawn));
		auto* Hostile = Scene.World->SpawnActor<AWCombatTarget>(FVector(300, 0, 100), FRotator::ZeroRotator);
		Hostile->FindComponentByClass<UWCombatTeamComponent>()->TeamId = 2;
		Hostile->FindComponentByClass<UWCombatTeamComponent>()->HostileTeamIds = {1};
		UGameplayStatics::ApplyDamage(Scene.Pawn, 100000, nullptr, Hostile, nullptr);
		TestTrue(TEXT("Actual death fails the attempt"), Scene.Pawn->FindComponentByClass<UWHealthComponent>()->IsDead() &&
			Scene.World->GetGameState<AWMissionGameState>()->HasResult());
		TestFalse(TEXT("Failed attempt has no NPC receipt"), Scene.Profile->GetState().RewardReceipts.Contains(FailedAttempt));
	}
	FGuid SuccessAttempt;
	FWMissionResult Success;
	{
		FNpcBoundaryWorld Scene(true);
		auto* P = Scene.Profile;
		if (!TestTrue(TEXT("Migrated LocalPlayer ready"), P->IsReady()))
			return false;
		TestTrue(TEXT("Migration preserves equipment and archives retired learning"), P->GetState().PermanentRunes.Contains(RuneId) &&
			P->GetState().ArchivedLearnedNodes.Contains(TEXT("Retired.Rescue")) && P->GetState().LearnedNodes.IsEmpty() &&
			P->GetState().CircleNodes.OrderIndependentCompareEqual(Seed.CircleNodes) &&
			P->GetState().HotbarNodes.OrderIndependentCompareEqual(Seed.HotbarNodes));
		TestTrue(TEXT("Restart discards failed/aborted recruitment"), !P->GetState().RewardReceipts.Contains(AbortedAttempt) &&
			!P->GetState().RewardReceipts.Contains(FailedAttempt) && P->GetState().RecruitedNpcIds.IsEmpty());
		auto* State = Scene.World->GetGameState<AWMissionGameState>();
		TestFalse(TEXT("Mission NPC cannot train"), Scene.Npc->TryInteract(Scene.Pawn));
		TestFalse(TEXT("Unfinished objective cannot extract"), Scene.Exit->TryInteract(Scene.Pawn));
		FWMissionResult Forged;
		Forged.AttemptId = State->GetAttemptId();
		Forged.MissionId = State->GetMissionId();
		Forged.RequiredObjectives = Forged.CompletedObjectives = 1;
		Forged.bSucceeded = true;
		int64 Granted = 0;
		TestEqual(TEXT("Uncompleted designated rescue proof rejected"), P->TryRewardSuccess(Forged, 100, Granted, {}, {Trainer}), EWProgressionResult::InvalidReward);
		TestTrue(TEXT("Registered designated rescue completes"), Scene.Rescue->TryInteract(Scene.Pawn));
		TestFalse(TEXT("Repeated rescue rejected"), Scene.Rescue->TryInteract(Scene.Pawn));
		TestFalse(TEXT("Rescue alone does not recruit"), P->GetState().RecruitedNpcIds.Contains(Trainer));
		FWProgressionSaveStore::bFailSavesForTests = true;
		TestFalse(TEXT("Failed success save retains extraction"), Scene.Exit->TryInteract(Scene.Pawn));
		TestTrue(TEXT("Failed success has no receipt or recruitment"), !State->HasResult() && !P->HasPendingSettlement());
		FWProgressionSaveStore::bFailSavesForTests = false;
		TestTrue(TEXT("Success save can retry once"), Scene.Exit->TryInteract(Scene.Pawn));
		Success = State->GetResult();
		SuccessAttempt = Success.AttemptId;
		TestTrue(TEXT("Durable NPC candidate awaits station"), P->HasPendingSettlement() &&
			P->GetState().RewardReceipts[SuccessAttempt].RescuedNpcIds.Contains(Trainer) && P->GetState().RecruitedNpcIds.IsEmpty());
		TestEqual(TEXT("Identical receipt is idempotent"), P->TryRewardSuccess(Success, 100, Granted, {}, {Trainer}), EWProgressionResult::AlreadyRewarded);
		TestEqual(TEXT("Changed NPC receipt rejected"), P->TryRewardSuccess(Success, 100, Granted), EWProgressionResult::InvalidReward);
	}
	{
		FNpcBoundaryWorld Scene(false, true);
		auto* P = Scene.Profile;
		TestTrue(TEXT("Failed station settlement retains durable candidate"), P->HasPendingSettlement() && P->GetState().RecruitedNpcIds.IsEmpty());
		TestFalse(TEXT("Pending settlement blocks training"), Scene.Npc->CanInteract(Scene.Pawn));
		const int64 BeforeSettle = P->GetRevision();
		TestEqual(TEXT("Settlement retry commits recruitment"), P->TrySettleMaterials(), EWProgressionResult::Accepted);
		TestEqual(TEXT("Recruitment and receipt use one revision"), P->GetRevision(), BeforeSettle + 1);
		TestEqual(TEXT("Repeated settlement does not grant again"), P->TrySettleMaterials(), EWProgressionResult::AlreadyRewarded);
		TestTrue(TEXT("Recruited NPC becomes visible"), !Scene.Npc->IsHidden());
		FWTrainingRequest Request;
		Scene.World->GetAuthGameMode<AWFireStationGameMode>()->OnTrainingRequested.AddLambda(
			[&Request](APlayerController*, AWTrainingNpc*, FGuid Token) { Request.SessionId = Token; });
		TestTrue(TEXT("F-domain interaction begins training session"), Scene.Npc->TryInteract(Scene.Pawn));
		Request.OwnerId = P->GetOwnerId();
		Request.Revision = P->GetRevision();
		Request.NpcId = Trainer;
		Request.NodeId = RescueII;
		TestEqual(TEXT("Tier II checks prerequisite"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::MissingPrerequisite);
		Request.NodeId = RescueI;
		auto Wrong = Request;
		Wrong.OwnerId = FGuid::NewGuid();
		TestEqual(TEXT("Wrong owner rejected"), P->TryTrain(Scene.Npc, Wrong), EWProgressionResult::StaleRequest);
		Wrong = Request;
		Wrong.NodeId = TEXT("NotOffered");
		TestEqual(TEXT("NPC offered list enforced"), P->TryTrain(Scene.Npc, Wrong), EWProgressionResult::Unavailable);
		Scene.Pawn->SetActorLocation(FVector(10000, 0, 100));
		TestEqual(TEXT("Execution checks distance"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::Unavailable);
		Scene.Pawn->SetActorLocation(FVector(0, 0, 100));
		const int64 Currency = P->GetState().Currency;
		FWProgressionSaveStore::bFailSavesForTests = true;
		TestEqual(TEXT("Training save failure"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::SaveFailed);
		TestTrue(TEXT("Failed purchase rolls back both fields"), P->GetState().Currency == Currency && !P->GetState().LearnedNodes.Contains(RescueI));
		FWProgressionSaveStore::bFailSavesForTests = false;
		TestEqual(TEXT("Training retries after failure"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::Accepted);
		TestEqual(TEXT("Cost deducted once"), P->GetState().Currency, Currency - 30);
		TestEqual(TEXT("Old revision rejected"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::StaleRequest);
		Request.Revision = P->GetRevision();
		TestEqual(TEXT("Learned node cannot charge twice"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::AlreadyLearned);
		for (FName Id : {RescueII, Supply})
		{
			Request.NodeId = Id;
			Request.Revision = P->GetRevision();
			TestEqual(TEXT("Follow-up passive purchase"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::Accepted);
		}
		const auto Benefits = P->GetBenefits();
		TestTrue(TEXT("Incremental tiers add and duration takes maximum"), FMath::IsNearlyEqual(Benefits.RescueSpeedBonus, .2f) && Benefits.RescueSpeedSeconds == 8);
		auto* Learned = Scene.Pawn->FindComponentByClass<UWLearnedSkillsComponent>();
		auto UpdateSpeedFromInput = [&Scene]()
		{
			const auto* Input = Cast<UEnhancedInputComponent>(Scene.Pawn->InputComponent);
			const auto* Controller = Cast<AWPlayerController>(Scene.PC);
			if (!Input || !Controller || !Controller->MoveAction)
				return false;
			for (const auto& Binding : Input->GetActionEventBindings())
				if (Binding->GetAction() == Controller->MoveAction && Binding->GetTriggerEvent() == ETriggerEvent::Triggered)
				{
					Binding->Execute(FInputActionInstance(Controller->MoveAction));
					return true;
				}
			return false;
		};
		TestTrue(TEXT("Actual movement input binding"), UpdateSpeedFromInput());
		const float BaseSpeed = Scene.Pawn->GetCharacterMovement()->MaxWalkSpeed;
		Learned->NotifyRescueSuccess();
		TestTrue(TEXT("Actual movement input receives rescue multiplier"), UpdateSpeedFromInput());
		TestTrue(TEXT("Learned passive reaches actual movement speed"), FMath::IsNearlyEqual(Scene.Pawn->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed * 1.2f));
		auto Candidate = P->GetState();
		int64 Granted = 0;
		TestEqual(TEXT("Next successful reward uses same bonus calculator"), P->GetRules().Reward(Candidate, FGuid::NewGuid(), TEXT("NextMission"), 100, Granted), EWProgressionResult::Accepted);
		TestEqual(TEXT("Supply adds ten percent"), Granted, int64(110));
		TestEqual(TEXT("Previous receipt never recalculated"), P->TryRewardSuccess(Success, 100, Granted, {}, {Trainer}), EWProgressionResult::AlreadyRewarded);
		TestEqual(TEXT("Previous amount remains fixed"), Granted, int64(100));
		Candidate.Currency = 0;
		Candidate.LearnedNodes.Empty();
		TestEqual(TEXT("Cost checks balance"), P->GetRules().CanPurchase(Candidate, RescueI), EWProgressionResult::InsufficientCurrency);
		// 저장된 Designer의 필수 바인딩과 카드 요청을 실제 위젯 인스턴스에서 검사한다.
		auto* Screen = CreateWidget<UWTrainingWidget>(Scene.PC, LoadClass<UWTrainingWidget>(nullptr,
			TEXT("/Game/UI/Training/WBP_PassiveTraining.WBP_PassiveTraining_C")));
		if (TestNotNull(TEXT("Saved training widget instantiates"), Screen))
		{
			FWTrainingView View;
			View.Name = P->GetTrainingRules().Find(Trainer)->DisplayName;
			for (FName Id : {RescueI, RescueII, Supply})
			{
				FWTrainingNodeView Item;
				Item.Name = P->GetRules().GetNodes()[Id].DisplayName;
				Item.Request = Request;
				Item.Request.NodeId = Id;
				Item.bCanTrain = true;
				View.Nodes.Add(Item);
			}
			Screen->Apply(View);
			auto* List = Cast<UPanelWidget>(Screen->GetWidgetFromName(TEXT("NodeList")));
			TestTrue(TEXT("Saved Designer receives three training cards"), List && List->GetChildrenCount() == 3);
			if (List && List->GetChildrenCount() == 3)
			{
				bool bForwarded = false;
				Screen->OnTrainRequested.AddLambda([&bForwarded](const FWTrainingRequest& Value) { bForwarded = Value.NodeId == RescueI; });
				auto* Card = Cast<UUserWidget>(List->GetChildAt(0));
				Cast<UButton>(Card->GetWidgetFromName(TEXT("TrainButton")))->OnClicked.Broadcast();
				TestTrue(TEXT("Designer button forwards value request"), bForwarded);
				Screen->OnTrainRequested.Clear();
			}
		}
		Scene.Npc->EndTrainingSession(Request.SessionId);
		Request.Revision = P->GetRevision();
		TestEqual(TEXT("Closed session cannot submit"), P->TryTrain(Scene.Npc, Request), EWProgressionResult::Unavailable);
	}
	{
		FNpcBoundaryWorld Scene(true, false, false);
		TestTrue(TEXT("Ordinary citizen still rescues once"), Scene.Rescue->TryInteract(Scene.Pawn));
		FWMissionResult Ordinary;
		auto* State = Scene.World->GetGameState<AWMissionGameState>();
		Ordinary.AttemptId = State->GetAttemptId();
		Ordinary.MissionId = State->GetMissionId();
		Ordinary.RequiredObjectives = Ordinary.CompletedObjectives = 1;
		Ordinary.bSucceeded = true;
		TSet<FName> Npcs;
		TestTrue(TEXT("Ordinary rescue never becomes recruitment"), Scene.World->GetAuthGameMode<AWMissionGameMode>()->GetRescuedNpcsForSuccess(Ordinary, Npcs) && Npcs.IsEmpty());
	}
	{
		FNpcBoundaryWorld Scene(true);
		TestTrue(TEXT("Replayed story can rescue the same NPC"), Scene.Rescue->TryInteract(Scene.Pawn));
		TestTrue(TEXT("Replayed story success"), Scene.Exit->TryInteract(Scene.Pawn));
		TestEqual(TEXT("Automatic supply applies at actual success save"), Scene.World->GetGameState<AWMissionGameState>()->GetResult().CurrencyReward, int64(110));
	}
	{
		FNpcBoundaryWorld Scene(false);
		TestEqual(TEXT("Replayed story never duplicates recruited NPC"), Scene.Profile->GetState().RecruitedNpcIds.Num(), 1);
		TestTrue(TEXT("New LocalPlayer restores recruitment and three passives"), Scene.Profile->GetState().RecruitedNpcIds.Contains(Trainer) &&
			Scene.Profile->GetState().LearnedNodes.Num() == 3 && !Scene.Profile->HasPendingSettlement());
		TestTrue(TEXT("Permanent inventory and original receipt remain"), Scene.Profile->GetState().PermanentRunes.Contains(RuneId) && Scene.Profile->GetState().RewardReceipts.Contains(OldAttempt));
		TestEqual(TEXT("Automatic benefits restored"), Scene.Profile->GetBenefits().CurrencyBonusBasisPoints, 1000);
	}
	return true;
}
#endif
