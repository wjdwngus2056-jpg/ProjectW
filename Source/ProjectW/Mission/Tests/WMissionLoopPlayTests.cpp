// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/Mission/Framework/WMissionGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/WorldObjects/WMissionPanel.h"
#include "ProjectW/Actors/WorldObjects/WPortal.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Travel/WMissionResultTransfer.h"
#include "ProjectW/UI/Mission/WMissionLoopHUD.h"
#include "ProjectW/UI/Mission/WMissionBoardWidget.h"

namespace
{
	/** 실제 -game 월드를 사용한다. 맵/캐릭터/컨트롤러를 테스트용으로 대체하지 않는다. */
	class FWMissionRoundTripCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWMissionRoundTripCommand(FAutomationTestBase* InTest, bool bInBoardOnly = false)
			: Test(InTest), bBoardOnly(bInBoardOnly) {}
		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline) { Test->AddError(FString::Printf(TEXT("Round trip timed out at stage %d, round %d"), Stage, Round)); return true; }
			if (Now < NextAction) return false;
			UWorld* World = nullptr;
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay()) { World = Context.World(); break; }
			}
			if (!World) return false;
			AWPlayerController* Controller = nullptr;
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				AWPlayerController* Candidate = Cast<AWPlayerController>(It->Get());
				if (Candidate && Candidate->IsLocalController() && Candidate->GetLocalPlayer()) { Controller = Candidate; break; }
			}
			AWPlayerCharacter* Player = Controller ? Cast<AWPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Controller || !Player) return false;
			auto Next = [this, Now](int32 NewStage) { Stage = NewStage; NextAction = Now + 0.25; Deadline = Now + 60.0; };
			auto Interact = [this, Controller, Player](AActor* Target)
			{
				if (!Target) { Test->AddError(TEXT("Missing interaction target in shipped map")); return false; }
				Player->SetActorLocation(Target->GetActorLocation() + FVector(-110, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				if (!Test->TestEqual(TEXT("Existing nearest-target interaction route"), Player->FindInteractionTarget(), Target)) return false;
				UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer());
				if (!Input || !Controller->InteractionAction) { Test->AddError(TEXT("Interaction input asset missing")); return false; }
				Input->InjectInputForAction(Controller->InteractionAction, FInputActionValue(true), {}, {});
				return true;
			};
			if (Stage == 0)
			{
				AWFireStationGameMode* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station) return false;
				Test->TestNotNull(TEXT("Station HUD available"), Cast<AWMissionLoopHUD>(Controller->GetHUD()));
				Test->TestTrue(TEXT("Station selection is fresh"), Station->GetSelectedMissionId().IsNone());
				if (Round > 0)
				{
					Test->TestTrue(TEXT("Station received confirmed attempt"), Station->HasLastResult() && Station->GetLastResult().AttemptId == PreviousAttempt);
					Test->TestEqual(TEXT("Station received expected outcome"), Station->GetLastResult().bSucceeded, Round <= 3);
					FWMissionResult Consumed;
					Test->TestFalse(TEXT("Transfer was consumed once"), World->GetGameInstance()->GetSubsystem<UWMissionResultTransfer>()->Consume(Consumed));
				}
				if (Round == 5) { Test->AddInfo(TEXT("Three success round trips, unknown MissionId and missing MissionId returned to station.")); return true; }
				if (Round >= 3)
				{
					UGameplayStatics::OpenLevel(World, TEXT("/Game/Level/L_Prototype_Mission"), true, Round == 3 ? TEXT("MissionId=Unknown") : TEXT(""));
					Next(3); return false;
				}
				TActorIterator<AWMissionPanel> Panel(World);
				if (!Interact(Panel ? *Panel : nullptr)) return true;
				Next(1); return false;
			}
			if (Stage == 1)
			{
				AWFireStationGameMode* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station) return false;
				// E로 연 등록 메뉴가 준비될 때까지 기존 맵의 실제 비동기 경로를 사용한다.
				TArray<UUserWidget*> Boards;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Boards, UWMissionBoardWidget::StaticClass(), true);
				if (Boards.IsEmpty()) return false;
				Test->TestTrue(TEXT("Opening the board does not select a mission"), Station->GetSelectedMissionId().IsNone());
				const FName ChosenId(bBoardOnly ? TEXT("Mission_FirstCourtyard") : TEXT("Mission_Test"));
				const auto& Offers = Station->GetMissionOffers();
				const int32 Row = Offers.IndexOfByPredicate([ChosenId](const FWStationMissionOffer& Offer) { return Offer.MissionId == ChosenId; });
				const auto* List = Cast<UPanelWidget>(Boards[0]->GetWidgetFromName(TEXT("MissionList")));
				if (!Test->TestTrue(TEXT("The Designer list renders each offer"), List && List->GetChildrenCount() == Offers.Num() && Row != INDEX_NONE)) return true;
				auto* Entry = Cast<UUserWidget>(List->GetChildAt(Row));
				auto* Choose = Entry ? Cast<UButton>(Entry->GetWidgetFromName(TEXT("ChooseButton"))) : nullptr;
				if (!Test->TestNotNull(TEXT("The Designer entry has a choice button"), Choose)) return true;
				Choose->OnClicked.Broadcast();
				if (!Test->TestEqual(TEXT("The clicked row becomes the selected mission"), Station->GetSelectedMissionId(), ChosenId)) return true;
				TActorIterator<AWPortal> Portal(World);
				if (!Interact(Portal ? *Portal : nullptr)) return true;
				Next(2); return false;
			}
			AWMissionGameState* State = World->GetGameState<AWMissionGameState>();
			if (!State) return false;
			if (Stage == 2)
			{
				Test->TestTrue(TEXT("Mission starts in progress"), State->GetPhase() == EWMissionPhase::InProgress);
				if (bBoardOnly)
				{
					Test->TestEqual(TEXT("Portal entered the clicked courtyard mission"), State->GetMissionId(), FName(TEXT("Mission_FirstCourtyard")));
					return true;
				}
				Test->TestEqual(TEXT("MissionId read from portal options"), State->GetMissionId(), FName(TEXT("Mission_Test")));
				Test->TestEqual(TEXT("Redeploy resets progress"), State->GetCompletedObjectives(), 0);
				Test->TestFalse(TEXT("Redeploy has no result"), State->HasResult());
				Test->TestTrue(TEXT("Redeploy issues fresh attempt ID"), State->GetAttemptId().IsValid() && State->GetAttemptId() != PreviousAttempt);
				UWSkillComponent* Skills = Player->FindComponentByClass<UWSkillComponent>();
				Test->TestTrue(TEXT("Existing Bolt fires on each new attempt"), Skills && Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::RightVector).IsAccepted());
				TActorIterator<AWRescueTarget> Objective(World);
				if (!Interact(Objective ? *Objective : nullptr)) return true;
				Next(3); return false;
			}
			if (Stage == 3)
			{
				// 화재는 환경 상태다. 구조·모든 지정 적 처치 후 실제 지점에서만 성공을 요청한다.
				if (Round < 3 && !State->HasResult())
				{
					if (!State->IsObjectiveCompleted(TEXT("RescueCitizen")))
						return false;

					Test->TestTrue(TEXT("Objectives or extraction remain playable"), State->GetPhase() == EWMissionPhase::InProgress || State->IsExtractionAvailable());
					// 기존 왕복 테스트도 실제 추가 목표를 공통 Bolt 경로로 처리한다. 구조만으로 성공하지 않는다.
					if (!State->AreRequiredObjectivesComplete())
					{
						for (TActorIterator<AWCombatTarget> It(World); It; ++It)
						{
							if (It->FindComponentByClass<UWHealthComponent>()->IsDead())
								continue;

							Player->SetActorLocation(It->GetActorLocation() + FVector(-350, 0, 0), false, nullptr, ETeleportType::TeleportPhysics);
							Player->FindComponentByClass<UWSkillComponent>()->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector);
							break;
						}
						NextAction = Now + 0.3;
						return false;
					}
					Test->TestFalse(TEXT("Development result route disabled"), World->GetAuthGameMode<AWMissionGameMode>()->TryFinishDevelopmentMission(Controller));
					TActorIterator<AWMissionExtractionPoint> Exit(World);
					if (!Interact(Exit ? *Exit : nullptr)) return true;
					PreviousAttempt = State->GetAttemptId();
					++Round;
					Next(0);
					return false;
				}
				if (!State->HasResult()) return false;
				Test->TestEqual(TEXT("Confirmed expected result"), State->GetResult().bSucceeded, Round < 3);
				Test->TestEqual(TEXT("Confirmed objective count"), State->GetCompletedObjectives(), Round < 3 ? State->GetRequiredObjectives() : 0);
				Test->TestFalse(TEXT("Result contains explanation"), State->GetResult().Message.IsEmpty());
				PreviousAttempt = State->GetAttemptId();
				TActorIterator<AWRescueTarget> Objective(World);
				if (Objective) Test->TestFalse(TEXT("Repeated completion rejected"), Objective->TryInteract(Player));
				Test->TestTrue(TEXT("Result blocks new Bolt requests"), Player->FindComponentByClass<UWSkillComponent>()->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::RightVector).Status == EWAbilityRequestStatus::Unavailable);
				if (FParse::Param(FCommandLine::Get(), TEXT("MissionLoopScreenshots")))
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("MissionLoopScreenshots/Round%dResult.png"), Round), true, false);
				}
				Next(4); return false;
			}
			if (Stage == 4)
			{
				AWMissionLoopHUD* HUD = Cast<AWMissionLoopHUD>(Controller->GetHUD());
				if (!Test->TestNotNull(TEXT("Result HUD available"), HUD)) return true;
				// 결과 UI 클릭 콜백으로 복귀 요청을 보낸다. 규칙은 GameMode가 다시 검증한다.
				HUD->NotifyHitBoxClick(TEXT("ReturnToStation"));
				Test->TestTrue(TEXT("Return accepted"), State->GetPhase() == EWMissionPhase::Returning);
				Test->TestFalse(TEXT("Repeated return rejected"), World->GetAuthGameMode<AWMissionGameMode>()->TryReturnToStation(Controller));
				++Round;
				Next(0); return false;
			}
			return false;
		}
	private:
		FAutomationTestBase* Test;
		bool bBoardOnly;
		int32 Stage = 0;
		int32 Round = 0;
		FGuid PreviousAttempt;
		double NextAction = 0;
		double Deadline = FPlatformTime::Seconds() + 60.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionPlayRoundTripTest, "ProjectW.MissionLoop.PlayRoundTrip",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FWMissionPlayRoundTripTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FWMissionRoundTripCommand(this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionBoardDepartureTest, "ProjectW.MissionLoop.BoardDeparture",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FWMissionBoardDepartureTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FWMissionRoundTripCommand(this, true));
	return true;
}
#endif
