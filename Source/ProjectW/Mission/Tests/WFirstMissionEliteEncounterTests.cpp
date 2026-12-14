// Copyright (C) 2026 TeamW. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "BrainComponent.h"
#include "Components/Button.h"
#include "Components/CapsuleComponent.h"
#include "Components/PanelWidget.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/UI/Rewards/WRuneRewardWidget.h"

namespace
{
	/** 저장 미션의 공격 선택·반격·기존 보상 왕복만 관찰한다. 처치 진행은 직접 피해로 통제한다. */
	class FWFirstMissionEliteFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWFirstMissionEliteFlow(FAutomationTestBase* InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Elite encounter timeout stage=%d"), Stage));
				return true;
			}
			UWorld* World = nullptr;
			for (const auto& Context : GEngine->GetWorldContexts())
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					World = Context.World();
			auto* PC = World ? Cast<AWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Player = PC ? Cast<AWPlayerCharacter>(PC->GetPawn()) : nullptr;
			auto* Profile = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
			if (!Player || !Profile || !Profile->IsReady())
				return false;
			const FName Material(TEXT("Material.RawWaterStone"));
			if (Stage == 0)
			{
				if (!World->GetAuthGameMode<AWFireStationGameMode>())
					return false;
				MaterialBefore = Profile->GetState().RuneMaterials.FindRef(Material);
				UGameplayStatics::OpenLevel(World, TEXT("/Game/Level/L_FirstMission_Blockout"), true,
					TEXT("MissionId=Mission_FirstCourtyard?MissionSeed=0"));
				Stage = 1;
				return false;
			}
			if (Stage == 8)
			{
				if (!World->GetAuthGameMode<AWFireStationGameMode>())
					return false;
				Test->TestEqual(TEXT("Original raw material settles once in station"), Profile->GetState().RuneMaterials.FindRef(Material), MaterialBefore + 1);
				Test->TestFalse(TEXT("Station consumes the pending settlement"), Profile->HasPendingMaterials());
				UE_LOG(LogTemp, Log, TEXT("EliteEncounter Runtime Passed: saved profile charge, dodge, recovery, First_Threat01, F raw reward, station settlement"));
				return true;
			}
			auto* State = World->GetGameState<AWMissionGameState>();
			// F 메뉴는 월드를 일시정지한다. 저장된 UI가 나타난 단계는 게임 시간 진행을 기다리지 않는다.
			if (!State || (State->GetPhase() != EWMissionPhase::InProgress && !State->IsExtractionAvailable()) ||
				(Stage != 6 && World->GetTimeSeconds() < NextAction))
				return false;
			if (Stage == 1)
			{
				for (TActorIterator<AWAICharacter> It(World); It; ++It)
					if (!It->IsAgentEnabled())
						return false;
				int32 Count = 0;
				for (TActorIterator<AWAICharacter> It(World); It; ++It)
				{
					++Count;
					if (auto* Goal = It->FindComponentByClass<UWMissionObjectiveComponent>(); Goal && Goal->GetObjectiveId() == TEXT("First_Threat01"))
						Elite = *It;
					if (auto* AI = Cast<AWAIController>(It->GetController()))
					{
						Test->TestTrue(TEXT("Actual profile started its tree"), AI->GetBrainComponent() && AI->GetBrainComponent()->IsRunning());
						AI->StopMovement();
						AI->GetBrainComponent()->StopLogic(TEXT("Elite encounter deterministic inspection"));
					}
					It->FindComponentByClass<UWSkillComponent>()->CancelAllAbilities();
				}
				if (!Test->TestTrue(TEXT("Original thirteen agents and elite exist"), Count == 13 && Elite.IsValid()))
					return true;
				Test->TestEqual(TEXT("Original four required objectives"), State->GetRequiredObjectives(), 4);
				Test->TestEqual(TEXT("Elite starts at original sixty HP"), Elite->FindComponentByClass<UWHealthComponent>()->GetHealth(), 60.f);
				Player->GetCharacterMovement()->DisableMovement();
				Start = Elite->GetActorLocation();
				FVector Target = Start + FVector(400, 0, 0);
				Target.Z += Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Elite->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				Player->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
				PlayerHealth = Player->FindComponentByClass<UWHealthComponent>()->GetHealth();
				auto* AI = CastChecked<AWAIController>(Elite->GetController());
				// 인지 후보만 주입한다. 실제 시야 획득과 조작감의 합격으로 확대하지 않는다.
				AI->GetAIPerceptionComponent()->RegisterStimulus(Player, FAIStimulus(*GetDefault<UAISense_Sight>(),
					1.f, Player->GetActorLocation(), Start));
				AI->GetAIPerceptionComponent()->ProcessStimuli();
				AI->TryExecuteAction(EWAIAction::EngageHostile);
				auto* Skills = Elite->FindComponentByClass<UWSkillComponent>();
				const auto Previews = Skills->GetActiveAttackTelegraphs();
				if (!Test->TestTrue(TEXT("Common AI selects saved charge ID"), Previews.Num() == 1 && Previews[0].AbilityId == TEXT("FirstMission.EliteCharge")))
					return true;
				Preview = Previews[0];
				Player->SetActorLocation(Target + FVector(0, 200, 0), false, nullptr, ETeleportType::TeleportPhysics);
				StartedAt = World->GetTimeSeconds();
				NextAction = StartedAt + 0.5;
				Stage = 2;
				return false;
			}
			auto* Skills = Elite.IsValid() ? Elite->FindComponentByClass<UWSkillComponent>() : nullptr;
			if (Stage == 2)
			{
				const auto Previews = Skills->GetActiveAttackTelegraphs();
				Test->TestTrue(TEXT("Saved windup keeps original position and direction"), Previews.Num() == 1 &&
					Previews[0].Footprint.Origin.Equals(Preview.Footprint.Origin) && Previews[0].Footprint.Rotation.Equals(Preview.Footprint.Rotation) && Elite->GetActorLocation().Equals(Start, 2));
				Stage = 3;
				NextAction = StartedAt + 1.9;
				return false;
			}
			if (Stage == 3)
			{
				Test->TestEqual(TEXT("Actual mission dodge receives no charge damage"), Player->FindComponentByClass<UWHealthComponent>()->GetHealth(), PlayerHealth);
				Test->TestTrue(TEXT("Saved charge reaches recovery after swept motion"), Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty() && Elite->GetActorLocation().X > Start.X + 50);
				CastChecked<AWAIController>(Elite->GetController())->TryExecuteAction(EWAIAction::EngageHostile);
				Test->TestTrue(TEXT("Common AI waits through recovery"), Skills->GetActiveAttackTelegraphs().IsEmpty());
				UGameplayStatics::ApplyDamage(Elite.Get(), 5, PC, Player, nullptr);
				Test->TestEqual(TEXT("Counterattack damages saved elite during recovery"), Elite->FindComponentByClass<UWHealthComponent>()->GetHealth(), 55.f);
				Stage = 4;
				NextAction = StartedAt + 3.2;
				return false;
			}
			if (Stage == 4)
			{
				Test->TestTrue(TEXT("Saved recovery releases walking and execution"), !Skills->HasActiveAbility() && Elite->GetCharacterMovement()->IsMovingOnGround());
				TActorIterator<AWRescueTarget> Rescue(World);
				if (!Rescue || !MoveForInteraction(Player, *Rescue))
				{
					Test->AddError(TEXT("Original rescue is not interactable"));
					return true;
				}
				Test->TestTrue(TEXT("Original rescue reports completion"), Rescue->TryInteract(Player));
				Stage = 5;
				NextAction = World->GetTimeSeconds() + 0.1;
				return false;
			}
			if (Stage == 5)
			{
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
					UGameplayStatics::ApplyDamage(*It, 100000, PC, Player, nullptr);
				Test->TestTrue(TEXT("Original designated elite death clears charge"), !Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty() && !Elite->FindComponentByClass<UWStatusCharacterMovement>()->HasActionMovement());
				TActorIterator<AWRuneRewardPickup> Reward(World);
				if (!Test->TestTrue(TEXT("Original elite raw reward still spawns"), !!Reward && Reward->GetCandidates().Num() == 1 && Reward->GetCandidates().Contains(Material)))
					return true;
				if (!Test->TestTrue(TEXT("Raw reward remains accessible"), MoveForInteraction(Player, *Reward)))
					return true;
				// 기존 F 공통 상호작용 Action을 주입하고 실제 Designer의 선택 버튼을 다음 틱에 사용한다.
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer())->InjectInputForAction(PC->InteractionAction, FInputActionValue(true), {}, {});
				Stage = 6;
				NextAction = World->GetTimeSeconds() + 0.3;
				return false;
			}
			if (Stage == 6)
			{
				TArray<UUserWidget*> Widgets;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UWRuneRewardWidget::StaticClass(), true);
				if (Widgets.IsEmpty())
					return false;
				auto* List = Cast<UPanelWidget>(Widgets[0]->GetWidgetFromName(TEXT("CandidateList")));
				if (!Test->TestTrue(TEXT("Saved raw reward UI has one candidate"), List && List->GetChildrenCount() == 1))
					return true;
				auto* Card = Cast<UUserWidget>(List->GetChildAt(0));
				auto* Button = Card ? Cast<UButton>(Card->GetWidgetFromName(TEXT("ChooseButton"))) : nullptr;
				if (!Test->TestNotNull(TEXT("Saved raw choice button"), Button))
					return true;
				Button->OnClicked.Broadcast();
				Test->TestEqual(TEXT("Original raw choice records one pending material"), Player->FindComponentByClass<UWInventoryComponent>()->GetRecoveredMaterials().FindRef(Material), int64(1));
				Stage = 7;
				return false;
			}
			if (Stage == 7)
			{
				if (!State->IsExtractionAvailable())
					return false;
				Test->TestEqual(TEXT("Original objectives reach four of four"), State->GetCompletedObjectives(), 4);
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				if (!Test->TestTrue(TEXT("Original extraction accepts normal request"), !!Exit && MoveForInteraction(Player, *Exit) && Exit->TryInteract(Player)))
					return true;
				Stage = 8;
			}
			return false;
		}

	private:
		bool MoveForInteraction(AWPlayerCharacter* Player, AActor* Target) const
		{
			auto* Interactable = Cast<IWInteractable>(Target);
			for (int32 Angle = 0; Interactable && Angle < 8; ++Angle)
			{
				Player->SetActorLocation(Target->GetActorLocation() + FRotator(0, Angle * 45, 0).Vector() * 100 + FVector(0, 0, 70), false, nullptr, ETeleportType::TeleportPhysics);
				if (Interactable->CanInteract(Player))
					return true;
			}
			return false;
		}

		FAutomationTestBase* Test;
		TWeakObjectPtr<AWAICharacter> Elite;
		FWAttackTelegraph Preview;
		FVector Start;
		float PlayerHealth = 0;
		int64 MaterialBefore = 0;
		double Deadline = FPlatformTime::Seconds() + 120;
		double NextAction = 0;
		double StartedAt = 0;
		int32 Stage = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFirstMissionEliteEncounterTest, "ProjectW.Mission.FirstMissionEliteEncounter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWFirstMissionEliteEncounterTest::RunTest(const FString& Parameters)
{
	// 실제 사용자 저장과 플레이 창에서는 이 자동 흐름을 시작할 수 없다.
	if (!FParse::Param(FCommandLine::Get(), TEXT("EliteEncounterValidation")) ||
		!FPaths::ProjectUserDir().Contains(TEXT("EliteEncounterValidationRuntime")))
	{
		AddError(TEXT("Requires isolated EliteEncounterValidationRuntime UserDir"));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWFirstMissionEliteFlow(this));
	return true;
}
#endif
