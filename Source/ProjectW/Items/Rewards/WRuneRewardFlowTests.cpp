// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneDropProfile.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "UnrealClient.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WEliteRuneRewardComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Items/Rewards/WRuneRewardSession.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"
#include "ProjectW/UI/Rewards/WRuneRewardWidget.h"

namespace
{
	int32 ItemCount(const UWInventoryComponent& Inventory)
	{
		return Inventory.GetSnapshot().Slots.FilterByPredicate([](const auto& S) { return S.Drag.ItemId.IsValid(); }).Num();
	}

	bool Move(UWInventoryComponent& Inventory, FName From, FName To)
	{
		const auto View = Inventory.GetSnapshot();
		const auto* Slot = View.Slots.FindByPredicate([From](const auto& S) { return S.SlotId == From; });
		if (!Slot)
			return false;
		auto Request = Slot->Drag;
		Request.TargetSlotId = To;
		FText Reason;
		return Inventory.TryMoveItem(Request, Reason);
	}

	/** 실제 저장 맵·입력·Designer 버튼·투사체를 한 시도에서 검사한다. 별도 UserDir로 사용자 저장을 보호한다. */
	class FWEliteRewardFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWEliteRewardFlow(FAutomationTestBase* InTest) : Test(InTest) {}
		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Elite reward flow timed out at stage %d"), Stage));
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
			if (!Player)
				return false;
			auto Next = [&](int32 NewStage, double Delay = 0.3) { Stage = NewStage; NextAction = Now + Delay; };
			if (Stage == 9)
			{
				if (auto* Station = World->GetAuthGameMode<AWFireStationGameMode>())
				{
					Test->TestTrue(TEXT("Success returned to station with same attempt"), Station->HasLastResult() &&
						Station->GetLastResult().AttemptId == Attempt && Station->GetLastResult().bSucceeded);
					Test->TestEqual(TEXT("New station has no mission rune"), ItemCount(*Player->FindComponentByClass<UWInventoryComponent>()), 0);
					return true;
				}
				return false;
			}
			auto* State = World->GetGameState<AWMissionGameState>();
			auto* Inventory = Player->FindComponentByClass<UWInventoryComponent>();
			auto* Session = Player->FindComponentByClass<UWRuneRewardSession>();
			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			if (!State || !Inventory || !Session || !Skills)
				return false;
			auto FindEnemy = [&](FName Id) -> AWCombatTarget*
			{
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
					if (It->FindComponentByClass<UWMissionObjectiveComponent>()->GetObjectiveId() == Id)
						return *It;
				return nullptr;
			};
			auto Shoot = [&](AWCombatTarget* Enemy)
			{
				if (!Enemy)
					return;
				const FVector Aim = Enemy->GetActorLocation();
				FVector Origin = Player->GetActorLocation();
				FCollisionQueryParams Query(SCENE_QUERY_STAT(EliteRewardTestShot), false, Player);
				// 실제 배치의 벽을 가로질러 자동 발사하지 않도록 명중 가능한 방향에서 접근한다.
				for (const FVector& Offset : { FVector(-180, 0, 0), FVector(180, 0, 0), FVector(0, -180, 0), FVector(0, 180, 0),
					FVector(-130, -130, 0), FVector(130, 130, 0), FVector(-130, 130, 0), FVector(130, -130, 0) })
				{
					FHitResult Hit;
					const FVector Candidate = Aim + Offset;
					if (World->SweepSingleByChannel(Hit, Candidate, Aim, FQuat::Identity, WCollisionChannels::SkillProjectile,
						FCollisionShape::MakeSphere(12), Query) && Hit.GetActor() == Enemy && !Hit.bStartPenetrating)
					{
						Origin = Candidate;
						break;
					}
				}
				Player->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
				FWAbilityContext Request;
				Request.AimDirection = (Aim - Origin).GetSafeNormal();
				Request.bHasAimLocation = true;
				Request.AimLocation = Aim;
				Skills->TryActivateAbility(TEXT("Test_Bolt"), Request);
			};
			auto Screen = [&]() -> UWRuneRewardWidget*
			{
				TArray<UUserWidget*> Widgets;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UWRuneRewardWidget::StaticClass(), true);
				return Widgets.IsEmpty() ? nullptr : Cast<UWRuneRewardWidget>(Widgets[0]);
			};
			if (Stage == 0)
			{
				if (State->HasResult())
				{
					Test->AddError(State->GetResult().Message.ToString());
					return true;
				}
				if (State->GetPhase() != EWMissionPhase::InProgress)
					return false;
				Attempt = State->GetAttemptId();
				if (!Test->TestEqual(TEXT("Explicit validation mission"), State->GetMissionId(), FName(TEXT("Mission_FirstCourtyard"))))
					return true;
				Test->TestEqual(TEXT("Rescue and all three enemies remain required"), State->GetRequiredObjectives(), 4);
				Test->TestEqual(TEXT("Courtyard starts without free development runes"), ItemCount(*Inventory), 0);
				int32 Elites = 0;
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
					Elites += It->FindComponentByClass<UWEliteRuneRewardComponent>()->bElite ? 1 : 0;
				Test->TestEqual(TEXT("Exactly one explicitly configured elite"), Elites, 1);
				Player->FindComponentByClass<UWHealthComponent>()->SetMaxHealth(10000);
				Player->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(10000);
				UClass* Bolt = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
				Test->TestTrue(TEXT("Existing bolt in first circle"), Skills->ApplyCircleLoadout({ { TEXT("Circle.1"), Bolt } }));
				TActorIterator<AWRescueTarget> Rescue(World);
				if (!Test->TestTrue(TEXT("Saved rescue exists"), !!Rescue))
					return true;
				Player->SetActorLocation(Rescue->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("Actual rescue interaction"), Rescue->TryInteract(Player));
				Next(1);
			}
			else if (Stage == 1)
			{
				auto* Elite = FindEnemy(TEXT("First_Threat01"));
				if (!Elite || !Elite->FindComponentByClass<UWHealthComponent>()->IsDead())
				{
					Shoot(Elite);
					Next(1, 0.7);
					return false;
				}
				TActorIterator<AWRuneRewardPickup> Pickup(World);
				if (!Test->TestTrue(TEXT("Elite death creates reward"), !!Pickup))
					return true;
				Reward = *Pickup;
				++Pickup;
				Test->TestFalse(TEXT("One death creates one reward"), !!Pickup);
				Offers = Reward->GetCandidates();
				Test->TestEqual(TEXT("First validation has three distinct candidates"), Offers.Num(), 3);
				Player->SetActorLocation(Reward->GetActorLocation() + FVector(-100, 0, 70), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestEqual(TEXT("Existing interaction discovery finds reward"), Player->FindInteractionTarget(), static_cast<AActor*>(Reward));
				auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
				Input->InjectInputForAction(PC->InteractionAction, FInputActionValue(true), {}, {});
				Next(2);
			}
			else if (Stage == 2)
			{
				auto* Widget = Screen();
				if (!Widget)
					return false;
				auto* List = Cast<UPanelWidget>(Widget->GetWidgetFromName(TEXT("CandidateList")));
				if (!Test->TestTrue(TEXT("Registered Designer renders all three cards"), List && List->GetChildrenCount() == 3))
					return true;
				for (int32 Index = 0; Index < List->GetChildrenCount(); ++Index)
				{
					auto* Card = Cast<UUserWidget>(List->GetChildAt(Index));
					const auto* Name = Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("RuneName")));
					const auto* Icon = Cast<UImage>(Card->GetWidgetFromName(TEXT("RuneIcon")));
					const auto* Compatible = Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("CompatibleSkillsText")));
					Test->TestTrue(TEXT("Card shows real name/icon/compatible skills"), Name && !Name->GetText().IsEmpty() &&
						Icon && Icon->GetBrush().GetResourceObject() && Compatible && !Compatible->GetText().IsEmpty());
					if (Offers[Index] == TEXT("Rune.WaterPressure") || Offers[Index] == TEXT("Rune.WaterPressureMastery"))
						SelectedIndex = Index;
				}
				if (FParse::Param(FCommandLine::Get(), TEXT("EliteRewardScreenshot")))
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/EliteRuneRewardSelection.png"), true, false);
				Next(20, 0.4);
			}
			else if (Stage == 20)
			{
				auto* Widget = Screen();
				Widget->RequestClose();
				Test->TestNull(TEXT("Closing releases request session"), Session->GetReward());
				Test->TestTrue(TEXT("Repeated interaction reopens fixed candidates"), Reward->TryInteract(Player));
				Test->TestTrue(TEXT("Candidates unchanged on reopen"), Offers == Reward->GetCandidates());
				Next(3);
			}
			else if (Stage == 3)
			{
				auto* Widget = Screen();
				if (!Widget)
					return false;
				for (int32 I = 0; I < 7; ++I)
					Inventory->TryGrantItem(TEXT("Development.WeaponContract"));
				Test->TestEqual(TEXT("Full inventory probe fills six storage slots"), ItemCount(*Inventory), 6);
				Test->TestTrue(TEXT("Stale reward ID rejected"), Reward->TryClaim(Session, FGuid::NewGuid(), Offers[0]) == EWRuneClaimResult::Unavailable);
				Test->TestTrue(TEXT("Candidate injection rejected"), Reward->TryClaim(Session, Reward->GetRewardId(), TEXT("Unknown")) == EWRuneClaimResult::Unavailable);
				auto* List = Cast<UPanelWidget>(Widget->GetWidgetFromName(TEXT("CandidateList")));
				auto* Card = Cast<UUserWidget>(List->GetChildAt(SelectedIndex));
				Cast<UButton>(Card->GetWidgetFromName(TEXT("ChooseButton")))->OnClicked.Broadcast();
				Test->TestTrue(TEXT("Full inventory retains object and same offers"), !Reward->IsConsumed() && Offers == Reward->GetCandidates());
				Test->TestTrue(TEXT("Designer shows full inventory recovery"), Widget->GetWidgetFromName(TEXT("InventoryFullMessage"))->GetVisibility() == ESlateVisibility::HitTestInvisible);
				Test->TestTrue(TEXT("Existing inventory API frees one storage slot"), Move(*Inventory, TEXT("Bag.01"), TEXT("Equipment.Weapon")));
				Selected = Offers[SelectedIndex];
				Cast<UButton>(Card->GetWidgetFromName(TEXT("ChooseButton")))->OnClicked.Broadcast();
				Test->TestTrue(TEXT("Successful choice consumes reward"), Reward->IsConsumed());
				Test->TestEqual(TEXT("Only chosen item added"), ItemCount(*Inventory), 7);
				Test->TestTrue(TEXT("Duplicate request cannot grant again"), Reward->TryClaim(Session, Reward->GetRewardId(), Selected) == EWRuneClaimResult::Unavailable);
				Test->TestNull(TEXT("Grant closes selection"), Session->GetReward());
				Test->TestTrue(TEXT("Chosen rune equips using existing circle move"), Move(*Inventory, TEXT("Bag.01"), TEXT("Circle.1.Socket.1")));
				const auto* Bolt = Skills->FindAbility(TEXT("Test_Bolt"));
				const auto Modifiers = Inventory->GetStatModifiers(Bolt->GetAbilityId(), Bolt->GetAbilityTags(), Bolt->GetSupportedStats(), Bolt->GetSupportedModifierFeatures());
				ExpectedSuppression = Selected == TEXT("Rune.WaterPressure") ? 50 : 65;
				Test->TestEqual(TEXT("Same-circle execution uses chosen modifiers"), WAbilityStats::Resolve(EWAbilityStat::Suppression, 25, Modifiers), ExpectedSuppression);
				Test->TestTrue(TEXT("Same tags without supported stat receive no effect"), Inventory->GetStatModifiers(Bolt->GetAbilityId(), Bolt->GetAbilityTags(), {}, {}).IsEmpty());
				auto* LaterEnemy = FindEnemy(TEXT("First_Threat02"));
				Fire = NewObject<UWFireStateComponent>(LaterEnemy);
				LaterEnemy->AddInstanceComponent(Fire.Get());
				Fire->MaximumIntensity = 1000;
				Fire->bStartsBurning = true;
				Fire->RegisterComponent();
				BeforeFire = Fire->GetIntensity();
				Shoot(LaterEnemy);
				Next(4, 0.8);
			}
			else if (Stage == 4)
			{
				Test->TestEqual(TEXT("Actual later combat bolt impact uses selected suppression"), BeforeFire - Fire->GetIntensity(), ExpectedSuppression);
				Next(5);
			}
			else if (Stage == 5)
			{
				for (FName Id : { FName(TEXT("First_Threat02")), FName(TEXT("First_Threat03")) })
				{
					auto* Enemy = FindEnemy(Id);
					if (Enemy && !Enemy->FindComponentByClass<UWHealthComponent>()->IsDead())
					{
						Shoot(Enemy);
						Next(5, 0.7);
						return false;
					}
				}
				Test->TestTrue(TEXT("All original objectives open extraction"), State->IsExtractionAvailable() && State->AreRequiredObjectivesComplete());
				TActorIterator<AWRuneRewardPickup> Pickup(World);
				Test->TestFalse(TEXT("Regular enemy deaths produce no extra rewards"), !!Pickup);
				// 종료 직전 미수령 보상도 열어 두어 실제 성공 정리에서 늦은 선택과 화면이 함께 닫히는지 확인한다.
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Items/Data/DT_RuneDrops.DT_RuneDrops"));
				const auto* Drop = Table->FindRow<FWRuneDropProfile>(TEXT("Elite.Validation"), TEXT("Test"));
				Reward = World->SpawnActor<AWRuneRewardPickup>(Drop->PickupClass, Exit->GetActorLocation() + FVector(0, 60, 40), FRotator::ZeroRotator);
				Test->TestTrue(TEXT("Unclaimed cleanup probe initialized"), Reward->InitializeReward(*Drop, Attempt, 2701));
				Player->SetActorLocation(Exit->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("Cleanup probe opens before actual extraction"), Reward->TryInteract(Player));
				Next(6);
			}
			else if (Stage == 6)
			{
				if (!Screen())
					return false;
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				Test->TestTrue(TEXT("Registered extraction accepts success"), Exit->TryInteract(Player));
				Test->TestTrue(TEXT("Mission rune ownership cleared at result"), Inventory->GetActiveAttempt() != Attempt &&
					!Inventory->GetSnapshot().Slots.ContainsByPredicate([&](const auto& S) { return S.DefinitionId == Selected; }));
				Test->TestNull(TEXT("Mission result closes unclaimed selection"), Session->GetReward());
				Test->TestTrue(TEXT("Late claim rejected after result"), Reward->TryClaim(Session, Reward->GetRewardId(), Selected) == EWRuneClaimResult::Unavailable);
				Test->TestFalse(TEXT("Old development finish API remains disabled"), World->GetAuthGameMode<AWMissionGameMode>()->TryFinishDevelopmentMission(PC));
				Next(9);
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		int32 Stage = 0;
		int32 SelectedIndex = 0;
		FGuid Attempt;
		FName Selected;
		TArray<FName> Offers;
		AWRuneRewardPickup* Reward = nullptr;
		TWeakObjectPtr<UWFireStateComponent> Fire;
		float BeforeFire = 0;
		float ExpectedSuppression = 0;
		double NextAction = 0;
		double Deadline = FPlatformTime::Seconds() + 180;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWEliteRuneRewardFlowTest, "ProjectW.Runes.EliteRewardFlow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWEliteRuneRewardFlowTest::RunTest(const FString& Parameters)
{
	// 가시적 사용자 창을 열기 전에 요청된 경계만 한 집중 검사로 확인한다.
	FWItemCatalog Catalog;
	FString Error;
	if (!TestTrue(TEXT("Existing four-tier catalog"), Catalog.Load(*GetDefault<UWItemSettings>(), Error)))
		return false;
	auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Items/Data/DT_RuneDrops.DT_RuneDrops"));
	const auto* Profile = Table ? Table->FindRow<FWRuneDropProfile>(TEXT("Elite.Validation"), TEXT("Test")) : nullptr;
	if (!TestNotNull(TEXT("Stored drop profile"), Profile))
		return false;
	auto Probe = *Profile;
	const auto Fixed = WRuneRewards::Roll(Probe, Catalog, 2701);
	TestTrue(TEXT("Same seed preserves exact order"), Fixed == WRuneRewards::Roll(Probe, Catalog, 2701));
	Probe.CandidateCount = 5;
	const auto DuplicateEntry = Probe.Entries[0];
	Probe.Entries.Add(DuplicateEntry);
	Probe.Entries.Add({ TEXT("Missing"), 100 });
	Probe.Entries.Add({ TEXT("Development.WeaponContract"), 100 });
	TestEqual(TEXT("Five requested from four valid IDs returns four unique"), WRuneRewards::Roll(Probe, Catalog, 10).Num(), 4);
	Probe.RarityChances = { { EWRuneRarity::Legendary, 1 } };
	TestEqual(TEXT("Single nonempty enabled tier shrinks safely"), WRuneRewards::Roll(Probe, Catalog, 10).Num(), 1);
	Probe.Entries.Empty();
	TestTrue(TEXT("Empty eligible pool returns no fake option"), WRuneRewards::Roll(Probe, Catalog, 10).IsEmpty());
	Probe = *Profile;
	Probe.RarityChances = { { EWRuneRarity::Common, 0 }, { EWRuneRarity::Rare, -1 } };
	TestTrue(TEXT("Disabled and invalid probabilities do not become rewards"), WRuneRewards::Roll(Probe, Catalog, 10).IsEmpty());
	{
		// 같은 등급에 여러 실제 정의가 있을 때 ID 가중치와 3~5개 설정을 함께 확인한다.
		auto* Settings = GetMutableDefault<UWItemSettings>();
		auto* Common = DuplicateObject<UDataTable>(Settings->CommonRuneTable.LoadSynchronous(), GetTransientPackage());
		const auto Definition = *Common->FindRow<FWRuneDefinition>(TEXT("Rune.WaterPressure"), TEXT("Test"));
		for (int32 Index = 2; Index <= 6; ++Index)
			Common->AddRow(FName(*FString::Printf(TEXT("Validation.Rune%d"), Index)), Definition);
		TGuardValue<TSoftObjectPtr<UDataTable>> Guard(Settings->CommonRuneTable, Common);
		TestTrue(TEXT("Expanded pool uses same definition resolver"), Catalog.Load(*Settings, Error));
		Probe.RarityChances = { { EWRuneRarity::Common, 1 } };
		Probe.Entries = { { TEXT("Rune.WaterPressure"), 1 }, { TEXT("Validation.Rune2"), 9 } };
		int32 HeavyFirst = 0;
		for (int32 Seed = 0; Seed < 1024; ++Seed)
			HeavyFirst += WRuneRewards::Roll(Probe, Catalog, Seed)[0] == TEXT("Validation.Rune2") ? 1 : 0;
		TestTrue(TEXT("Within-tier weight 9 dominates weight 1"), HeavyFirst > 820 && HeavyFirst < 1000);
		for (int32 Index = 3; Index <= 6; ++Index)
			Probe.Entries.Add({ FName(*FString::Printf(TEXT("Validation.Rune%d"), Index)), 1 });
		for (int32 Count = 3; Count <= 5; ++Count)
		{
			Probe.CandidateCount = Count;
			const auto Draw = WRuneRewards::Roll(Probe, Catalog, 71);
			TestEqual(TEXT("Configured candidate count supported"), Draw.Num(), Count);
			TestEqual(TEXT("Expanded pool stays unique"), TSet<FName>(Draw).Num(), Count);
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWEliteRewardFlow(this));
	return true;
}
#endif
