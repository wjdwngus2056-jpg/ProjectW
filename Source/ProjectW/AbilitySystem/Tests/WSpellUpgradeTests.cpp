// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Variants/WSpellUpgradeDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/WorldObjects/WSpellVariantPickup.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Placement/WMissionSeedLayout.h"
#include "ProjectW/Mission/Placement/WFirstMissionLayoutRules.h"
#include "GameFramework/PlayerStart.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/UI/Rewards/WRuneRewardWidget.h"

namespace
{
	/** 실제 첫 미션의 F/Designer 선택과 네 효과를 독립 출동으로 확인한다. */
	class FWSpellUpgradeFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWSpellUpgradeFlow(FAutomationTestBase* InTest) : Test(InTest) {}
		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Spell upgrade timeout cycle=%d stage=%d"), Cycle, Stage));
				return true;
			}
			if (Now < NextAction)
				return false;
			UWorld* World = nullptr;
			for (const auto& Context : GEngine->GetWorldContexts())
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					World = Context.World();
			auto* PC = World ? Cast<AWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Player = PC ? Cast<AWPlayerCharacter>(PC->GetPawn()) : nullptr;
			auto* Profile = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
			if (!Player || !Profile || !Profile->IsReady())
				return false;
			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			auto* Session = Player->FindComponentByClass<UWMissionVariantComponent>();
			auto Next = [&](int32 Value, double Delay = 0.35) { Stage = Value; NextAction = Now + Delay; };
			const bool bChannel = Cycle % 2 == 1;
			const bool bSlow = Cycle >= 2;
			const FName Variant(bChannel ? TEXT("WaterBolt.Channel") : TEXT("WaterBolt.Homing"));
			const FName Other(bChannel ? TEXT("WaterBolt.Homing.Splash") : TEXT("WaterBolt.Channel.Splash"));
			const FName Choice(*FString::Printf(TEXT("%s.%s"), *Variant.ToString(), bSlow ? TEXT("Slow") : TEXT("Splash")));
			const FName Base(TEXT("Test_Bolt"));
			const FName QBase(TEXT("PrototypeAreaPulse"));
			const FName QVariant(Cycle % 2 ? TEXT("AreaPulse.Vortex") : TEXT("AreaPulse.Barrage"));
			const FName QUpgrade(Cycle % 2 ? TEXT("AreaPulse.Vortex.Pressure") : TEXT("AreaPulse.Barrage.Baptism"));
			auto Screen = [&]() -> UWRuneRewardWidget*
			{
				TArray<UUserWidget*> Found;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Found, UWRuneRewardWidget::StaticClass(), true);
				return Found.IsEmpty() ? nullptr : Cast<UWRuneRewardWidget>(Found[0]);
			};
			auto Click = [&](int32 Index)
			{
				auto* Panel = Screen() ? Cast<UPanelWidget>(Screen()->GetWidgetFromName(TEXT("CandidateList"))) : nullptr;
				if (!Test->TestTrue(TEXT("Saved Designer presents current eligible cards"), Panel && Panel->GetChildrenCount() == Session->GetCandidates().Num()))
					return false;
				auto* Card = Cast<UUserWidget>(Panel->GetChildAt(Index));
				auto* Button = Card ? Cast<UButton>(Card->GetWidgetFromName(TEXT("ChooseButton"))) : nullptr;
				if (!Test->TestNotNull(TEXT("Saved Designer choice binding"), Button))
					return false;
				Button->OnClicked.Broadcast();
				return true;
			};
			auto OpenReward = [&](bool bKeepArrival = false, bool bInitial = false)
			{
				for (TActorIterator<AWSpellVariantPickup> It(World); It; ++It)
					if (It->GetOwner() == Player && !It->IsActorBeingDestroyed() &&
						It->GetClass()->GetPathName().Contains(TEXT("BP_SpellUpgradeReward")) == !(bKeepArrival || bInitial))
					{
						Reward = *It;
						if (!bKeepArrival)
							Player->SetActorLocation(It->GetActorLocation() + FVector(0, 0,
								Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 37.5f), false, nullptr, ETeleportType::TeleportPhysics);
						Test->TestTrue(TEXT("Reward is on reachable navigation floor"), It->CanInteract(Player));
						auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
						Input->InjectInputForAction(PC->InteractionAction, FInputActionValue(true), {}, {});
						return true;
					}
				return false;
			};

			if (Stage == 0)
			{
				auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station)
					return false;
				Test->TestNull(TEXT("Return restores base and removes mission upgrade"), Skills->FindMissionUpgrade(Base));
				Test->TestEqual(TEXT("Return restores actual Bolt class"), Skills->FindAbility(Base)->GetClass(),
					LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C")));
				Test->TestNull(TEXT("Return clears Q upgrade independently"), Skills->FindMissionUpgrade(QBase));
				Test->TestEqual(TEXT("Return restores Q base class"), Skills->FindAbility(QBase)->GetClass(),
					LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse.AS_PrototypeAreaPulse_C")));
				if (Cycle == 4)
					return true;
				if (!Test->TestTrue(TEXT("Station selects first mission"), Station->SelectMission(TEXT("Mission_FirstCourtyard"))) ||
					!Test->TestTrue(TEXT("Separate mission attempt starts"), Station->TryStartSelectedMission()))
					return true;
				Next(1);
			}
			else if (Stage == 1)
			{
				const auto* State = World->GetGameState<AWMissionGameState>();
				if (!State || State->GetPhase() != EWMissionPhase::InProgress)
					return false;
				Test->TestTrue(TEXT("New attempt has independent selection state"), State->GetAttemptId() != PreviousAttempt && !Skills->FindMissionUpgrade(Base));
				PreviousAttempt = State->GetAttemptId();
				MissionOrigin = Player->GetActorLocation();
				TActorIterator<AWFirstMissionLayoutRules> Rules(World);
				if (!Test->TestTrue(TEXT("Actual starting Pawn is outside the outer wall near its gate"), !!Rules &&
					Rules->IsOutsideBoundary(MissionOrigin, Player->GetCapsuleComponent()->GetScaledCapsuleRadius()) &&
					FVector::DistSquared2D(MissionOrigin, Rules->GetOuterGateCenter()) <= FMath::Square(Rules->GetArrivalStandOff() + 250.f) &&
					FVector::DotProduct(MissionOrigin - Rules->GetOuterGateCenter(), Rules->GetOuterGateInward()) < -(Rules->GetArrivalStandOff() - 150.f)))
					return true;
				TActorIterator<AWMissionSeedLayout> Layout(World);
				TActorIterator<APlayerStart> Entry(World);
				FVector InitialOffer, FollowupOffer;
				if (!Test->TestTrue(TEXT("Arrival and reward anchors are prepared before gameplay"), !!Layout && !!Entry &&
					Layout->FindFlowAnchor(TEXT("FirstMission.EntryVariant"), InitialOffer) &&
					Layout->FindFlowAnchor(TEXT("FirstMission.UpgradeRest"), FollowupOffer)))
					return true;
				Test->TestTrue(TEXT("Actual starting Pawn matches the relocated PlayerStart"),
					FVector::DistSquared(MissionOrigin, Entry->GetActorLocation()) < FMath::Square(5.f));
				Test->TestTrue(TEXT("Initial F offer is reachable without moving the starting Pawn"),
					FVector::DistSquared2D(MissionOrigin, InitialOffer) < FMath::Square(230.f) &&
					Rules->IsOutsideBoundary(InitialOffer, Player->GetCapsuleComponent()->GetScaledCapsuleRadius()));
				Test->TestTrue(TEXT("Follow-up reward occupies a separate encounter rest location"),
					FVector::DistSquared2D(MissionOrigin, FollowupOffer) > FMath::Square(650.f));
				if (!OpenReward(true))
					return false;
				Next(2);
			}
			else if (Stage == 2)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				const FGuid OldId = Session->GetOpenReward()->GetRewardId();
				Test->TestFalse(TEXT("Wrong reward GUID rejected"), Session->TryChoose(FGuid::NewGuid(), Variant));
				const FName First = bChannel ? QVariant : Variant;
				if (!Click(Session->GetCandidates().IndexOfByKey(First)))
					return true;
				Test->TestFalse(TEXT("Consumed first reward rejected"), Session->TryChoose(OldId, Variant));
				for (TActorIterator<AWSpellVariantPickup> It(World); It; ++It)
				{
					if (It->GetOwner() == Player && !It->IsActorBeingDestroyed() && It->GetClass()->GetPathName().Contains(TEXT("BP_SpellUpgradeReward")))
					{
						TActorIterator<AWMissionSeedLayout> Layout(World);
						FVector Expected;
						Test->TestTrue(TEXT("Follow-up spawns immediately at the fixed layout anchor"), !!Layout &&
							Layout->FindFlowAnchor(TEXT("FirstMission.UpgradeRest"), Expected) &&
							It->GetActorLocation().Equals(Expected + FVector(0, 0, 40), 1.f));
					}
				}
				// 순서를 바꿔도 다른 슬롯의 초회 기회가 남는다.
				if (bChannel)
				{
					Test->TestTrue(TEXT("Q choice preserves basic attack opportunity"), OpenReward(false, true));
					Next(20);
					return false;
				}
				if (!Test->TestTrue(TEXT("Follow-up offer spawned only after variant choice"), OpenReward()))
					return true;
				Next(3);
			}
			else if (Stage == 20)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				Test->TestTrue(TEXT("Only unchosen basic attack variants remain"), Session->GetCandidates().Num() == 2);
				if (!Click(Session->GetCandidates().IndexOfByKey(Variant)))
					return true;
				Test->TestTrue(TEXT("Both slots share existing follow-up location"), OpenReward());
				Next(3);
			}
			else if (Stage == 3)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				const auto Candidates = Session->GetCandidates();
				Test->TestTrue(TEXT("Only both chosen-variant upgrades offered"), Candidates.Num() == (bChannel ? 3 : 2) && Candidates.Contains(Choice) && !Candidates.Contains(Other));
				const FGuid Id = Session->GetOpenReward()->GetRewardId();
				Test->TestFalse(TEXT("Other-variant choice request rejected"), Session->TryChoose(Id, Other));
				Screen()->RequestClose();
				Test->TestTrue(TEXT("Reopen preserves same candidates"), Reward.IsValid() && Reward->TryInteract(Player) && Session->GetCandidates() == Candidates);
				if (Cycle == 0)
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/SpellUpgradeScreen.png"), true, false);
				if (bChannel)
				{
					// 보상 획득 전에 시작한 유지 실행은 이후에도 이전 스냅샷을 사용한다.
					FWAbilityContext Aim;
					Aim.AimDirection = FVector::ForwardVector;
					const auto Started = Skills->TryActivateAbility(Base, Aim);
					Test->TestTrue(TEXT("Channel begins before upgrade acquisition"), Started.IsAccepted());
					ExecutionId = Started.ExecutionId;
				}
				Next(4);
			}
			else if (Stage == 4)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				const FGuid Id = Session->GetOpenReward()->GetRewardId();
				const float CooldownBefore = Skills->GetCooldownRemaining(Base);
				if (!Click(bSlow ? 1 : 0))
					return true;
				Test->TestEqual(TEXT("Upgrade acquisition preserves remaining cooldown"), Skills->GetCooldownRemaining(Base), CooldownBefore);
				Test->TestFalse(TEXT("Duplicate upgrade reward rejected"), Session->TryChoose(Id, Choice));
				if (!Test->TestNotNull(TEXT("Chosen upgrade becomes next-cast state"), Skills->FindMissionUpgrade(Base)))
					return true;
				const auto* Table = GetDefault<UWSpellVariantSettings>()->UpgradeTable.LoadSynchronous();
				auto Invalid = *Table->FindRow<FWSpellUpgradeDefinition>(Choice, TEXT("Test"));
				Invalid.SlotId = TEXT("Hotbar.3");
				Test->TestFalse(TEXT("Wrong equipped slot rejected"), Skills->CanApplyMissionUpgrade(Invalid));
				Test->TestFalse(TEXT("One upgrade per slot enforced at acquisition"), Skills->ApplyMissionUpgrade(Choice, *Skills->FindMissionUpgrade(Base)));
				// 기본공격 강화를 먼저 소비해도 Q 초회와 후속 기회를 잃지 않는다.
				Test->TestTrue(TEXT("Next independent slot opportunity opens"), OpenReward(false, !bChannel));
				Next(bChannel ? 41 : 40);
			}
			else if (Stage == 40)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				Test->TestTrue(TEXT("Only unchosen Q variants remain"), Session->GetCandidates().Num() == 2 && Session->GetCandidates().Contains(QVariant));
				if (!Click(Session->GetCandidates().IndexOfByKey(QVariant)))
					return true;
				Test->TestTrue(TEXT("Q can use follow-up after basic upgrade"), OpenReward());
				Next(41);
			}
			else if (Stage == 41)
			{
				if (!Screen() || !Session->GetOpenReward())
					return false;
				Test->TestTrue(TEXT("Only compatible Q upgrade remains"), Session->GetCandidates().Num() == 1 && Session->GetCandidates().Contains(QUpgrade));
				const FName Wrong(Cycle % 2 ? TEXT("AreaPulse.Barrage.Baptism") : TEXT("AreaPulse.Vortex.Pressure"));
				Test->TestFalse(TEXT("Other Q variant upgrade is rejected"), Session->TryChoose(Session->GetOpenReward()->GetRewardId(), Wrong));
				if (!Click(0))
					return true;
				Test->TestNotNull(TEXT("Both slots own independent upgrades"), Skills->FindMissionUpgrade(QBase));
				Test->TestNotNull(TEXT("Basic upgrade survives Q selection"), Skills->FindMissionUpgrade(Base));
				// 충돌·피해는 실제 월드에서 검사하되 기존 임무 배치/난이도를 바꾸지 않는다.
				const FVector Origin = MissionOrigin + FVector(0, 0, 2000);
				Player->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
				Player->GetCharacterMovement()->SetComponentTickEnabled(false);
				auto SpawnTarget = [&](FVector Offset, bool bAlly = false)
				{
					auto* Target = World->SpawnActor<AWAICharacter>(Origin + Offset, FRotator::ZeroRotator);
					Target->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
					Target->GetCharacterMovement()->SetComponentTickEnabled(false);
					Target->GetCharacterMovement()->MaxWalkSpeed = 400;
					Target->FindComponentByClass<UWHealthComponent>()->SetDamageEnabled(true);
					auto* Team = Target->FindComponentByClass<UWCombatTeamComponent>();
					Team->TeamId = bAlly ? 1 : 2;
					Team->HostileTeamIds = { uint8(bAlly ? 2 : 1) };
					return Target;
				};
				Primary = SpawnTarget(FVector(400, 0, 0));
				Neighbor = SpawnTarget(FVector(400, 150, 0));
				Ally = SpawnTarget(FVector(500, 150, 0), true);
				Covered = SpawnTarget(FVector(400, -160, 0));
				auto* Wall = World->SpawnActor<AActor>();
				auto* Box = NewObject<UBoxComponent>(Wall);
				Wall->AddInstanceComponent(Box);
				Wall->SetRootComponent(Box);
				Box->SetBoxExtent(FVector(100, 10, 130));
				Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
				Box->RegisterComponent();
				Wall->SetActorLocation(Origin + FVector(400, -80, 0));
				FWAbilityContext Aim;
				Aim.AimDirection = FVector::ForwardVector;
				Aim.TargetActor = Primary.Get();
				if (!bChannel)
				{
					const auto Execution = Skills->TryActivateAbility(Base, Aim);
					Test->TestTrue(TEXT("Upgraded ability actually executes"), Execution.IsAccepted());
					ExecutionId = Execution.ExecutionId;
				}
				Next(5, bChannel ? 0.24 : 0.65);
			}
			else if (Stage == 5)
			{
				if (bChannel)
				{
					Test->TestEqual(TEXT("Channel upgrade cannot proc on each aim tick"), Neighbor->FindComponentByClass<UWHealthComponent>()->GetHealth(), 100.0f);
					Next(15, 0.42);
				}
				else
					Next(6, 0);
			}
			else if (Stage == 15)
			{
				Test->TestEqual(TEXT("Already running channel keeps old hit effects after acquisition"), Neighbor->FindComponentByClass<UWHealthComponent>()->GetHealth(), 100.0f);
				Test->TestTrue(TEXT("Already running channel does not acquire slow"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), 400.0f));
				Skills->ReleaseAbility(Base, ExecutionId);
				Primary->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(100);
				Next(13, Skills->GetCooldownRemaining(Base) + 0.05);
			}
			else if (Stage == 13)
			{
				FWAbilityContext Aim;
				Aim.AimDirection = FVector::ForwardVector;
				Aim.TargetActor = Primary.Get();
				const auto Execution = Skills->TryActivateAbility(Base, Aim);
				Test->TestTrue(TEXT("Next channel starts with acquired upgrade"), Execution.IsAccepted());
				ExecutionId = Execution.ExecutionId;
				Next(14, 0.24);
			}
			else if (Stage == 14)
			{
				Test->TestEqual(TEXT("New channel honors data contact interval"), Neighbor->FindComponentByClass<UWHealthComponent>()->GetHealth(), 100.0f);
				Next(6, 0.42);
			}
			else if (Stage == 6)
			{
				Skills->ReleaseAbility(Base, ExecutionId);
				const float Damage = 100 - Primary->FindComponentByClass<UWHealthComponent>()->GetHealth();
				const float Splash = 100 - Neighbor->FindComponentByClass<UWHealthComponent>()->GetHealth();
				Test->TestTrue(TEXT("Actual direct hit applies damage without splash duplicate"), bChannel ? Damage > 12 && Damage < 25 : FMath::IsNearlyEqual(Damage, 10.0f));
				Test->TestTrue(TEXT("Actual secondary damage follows per-shot/per-second data"), bSlow ? Splash == 0 : bChannel ? Splash >= 3 && Splash <= 5 : FMath::IsNearlyEqual(Splash, 4.0f));
				Test->TestEqual(TEXT("Allies excluded from splash"), Ally->FindComponentByClass<UWHealthComponent>()->GetHealth(), 100.0f);
				Test->TestEqual(TEXT("Cover blocks splash"), Covered->FindComponentByClass<UWHealthComponent>()->GetHealth(), 100.0f);
				if (bSlow)
				{
					Test->TestTrue(TEXT("Cold freeze or original slow changes actual movement maximum"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), bChannel ? 280.0f : 0.0f));
					Primary->GetCharacterMovement()->MaxWalkSpeed = 500;
					Test->TestTrue(TEXT("Other speed modifier survives while slowed"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), bChannel ? 350.0f : 0.0f));
					Next(7, bChannel ? 1.2 : 2.1);
				}
				else
					Next(8);
			}
			else if (Stage == 7)
			{
				auto* Status = Primary->FindComponentByClass<UWStatusEffectComponent>();
				const auto& Effect = Skills->FindMissionUpgrade(Base)->HitEffects[0];
				Test->TestTrue(TEXT("Identical slow refresh accepted"), Status && Status->RefreshSlow(Player, Effect.EffectId, Effect.Magnitude, Effect.Duration));
				Test->TestTrue(TEXT("Refresh does not stack magnitude"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), 350.0f));
				Next(9, 1.5);
			}
			else if (Stage == 9)
			{
				Test->TestTrue(TEXT("Refreshed slow outlives original expiration"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), 350.0f));
				Next(10, 1.1);
			}
			else if (Stage == 10)
			{
				Test->TestTrue(TEXT("Expiration preserves later base speed"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), 500.0f));
				const auto& Effect = Skills->FindMissionUpgrade(Base)->HitEffects[0];
				Primary->FindComponentByClass<UWStatusEffectComponent>()->RefreshSlow(Player, Effect.EffectId, Effect.Magnitude, Effect.Duration);
				Next(8);
			}
			else if (Stage == 8)
			{
				if (Cycle == 1)
				{
					TActorIterator<AWRescueTarget> Rescue(World);
					if (!Test->TestTrue(TEXT("Success has registered rescue"), !!Rescue))
						return true;
					Player->SetActorLocation(Rescue->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
					Test->TestTrue(TEXT("Registered rescue accepts interaction"), Rescue->TryInteract(Player));
					Next(11);
					return false;
				}
				// 실제 사망 실패가 미션 효과/후속 보상·지속 실행을 닫는 공용 경로다.
				UGameplayStatics::ApplyDamage(Player, 100000, nullptr, Primary.Get(), nullptr);
				Test->TestNull(TEXT("Failure clears acquired upgrade"), Skills->FindMissionUpgrade(Base));
				Test->TestNull(TEXT("Failure clears Q upgrade"), Skills->FindMissionUpgrade(QBase));
				Test->TestTrue(TEXT("Failure clears target status immediately"), FMath::IsNearlyEqual(Primary->GetCharacterMovement()->GetMaxSpeed(), bSlow ? 500.0f : 400.0f));
				Test->TestTrue(TEXT("Failure uses existing return request"), World->GetAuthGameMode<AWMissionGameMode>()->TryReturnToStation(PC));
				++Cycle;
				Next(0);
			}
			else if (Stage == 11)
			{
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
					UGameplayStatics::ApplyDamage(*It, 100000, PC, Player, nullptr);
				Next(12);
			}
			else if (Stage == 12)
			{
				const auto* State = World->GetGameState<AWMissionGameState>();
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				if (!State || !State->IsExtractionAvailable() || !Exit)
					return false;
				Player->SetActorLocation(Exit->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("Success uses registered extraction"), Exit->TryInteract(Player));
				Test->TestNull(TEXT("Success clears acquired upgrade"), Skills->FindMissionUpgrade(Base));
				Test->TestNull(TEXT("Success clears Q upgrade"), Skills->FindMissionUpgrade(QBase));
				++Cycle;
				Next(0);
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		int32 Stage = 0, Cycle = 0;
		double NextAction = 0, Deadline = FPlatformTime::Seconds() + 300;
		FGuid PreviousAttempt;
		FVector MissionOrigin;
		uint64 ExecutionId = 0;
		TWeakObjectPtr<AWSpellVariantPickup> Reward;
		TWeakObjectPtr<AWAICharacter> Primary, Neighbor, Ally, Covered;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWSpellUpgradeTest, "ProjectW.Skills.SpellVariantUpgrades",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWSpellUpgradeTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("SpellUpgradeValidation")) || !FPaths::ProjectUserDir().Contains(TEXT("SpellUpgradeValidation")))
	{
		AddError(TEXT("Use isolated -UserDir=.../SpellUpgradeValidation -SpellUpgradeValidation"));
		return false;
	}
	// 편집 가능한 게시판 추첨이 검사 대상을 누락하지 않도록 이 프로세스의 CDO만 준비한다.
	// 사용자 미션 DataTable과 저장 파일은 수정하지 않는다.
	for (const auto& Context : GEngine->GetWorldContexts())
		if (UWorld* World = Context.World(); Context.WorldType == EWorldType::Game && World)
			if (auto* Station = World->GetAuthGameMode<AWFireStationGameMode>())
			{
				FindFProperty<FIntProperty>(Station->GetClass(), TEXT("MissionOfferCount"))->SetPropertyValue_InContainer(
					Station->GetClass()->GetDefaultObject(), 100);
				UGameplayStatics::OpenLevel(World, TEXT("/Game/Level/L_Prototype_FireStation"));
				break;
			}
	ADD_LATENT_AUTOMATION_COMMAND(FWSpellUpgradeFlow(this));
	return true;
}
#endif
