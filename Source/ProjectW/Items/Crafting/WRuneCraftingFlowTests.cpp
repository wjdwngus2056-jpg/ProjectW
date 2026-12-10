// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneCrafting.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryWriter.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "UnrealClient.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Items/Rewards/WRuneRewardSession.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Systems/Progression/WProgressionSaveStore.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"
#include "ProjectW/UI/Inventory/WInventoryUIBridge.h"
#include "ProjectW/UI/Inventory/WRuneCraftingWidget.h"
#include "ProjectW/UI/Mission/WMissionLoopHUD.h"
#include "ProjectW/UI/Rewards/WRuneRewardWidget.h"

namespace
{
	const FName PermanentFlowMaterialId(TEXT("Material.RawWaterStone"));
	const FName PermanentFlowRecipeId(TEXT("Craft.WaterPressure"));
	const FName PermanentFlowRuneId(TEXT("Rune.CraftedWaterPressure"));

	template <typename T>
	T* RuneFlowScreen(UWorld* World)
	{
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, T::StaticClass(), true);
		return Widgets.IsEmpty() ? nullptr : Cast<T>(Widgets[0]);
	}

	bool MoveRune(UWInventoryComponent* Inventory, FGuid Id, FName Target)
	{
		const auto View = Inventory->GetSnapshot();
		const auto* Slot = View.Slots.FindByPredicate([Id](const auto& S) { return S.Drag.ItemId == Id; });
		if (!Slot)
			return false;
		auto Request = Slot->Drag;
		Request.TargetSlotId = Target;
		FText Reason;
		return Inventory->TryMoveItem(Request, Reason);
	}

	/** 구버전 봉투를 별도 슬롯에 만들어 파서 호환과 기존 필드 보존만 검사한다. */
	bool LegacyFixture(int32 Schema, FWProgressionState& State, FString& Error)
	{
		auto* Save = NewObject<UWProgressionSaveGame>();
		Save->SchemaVersion = Schema;
		Save->Revision = 7;
		Save->State = State;
		TArray<uint8> Payload;
		if (!UGameplayStatics::SaveGameToMemory(Save, Payload))
			return false;
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes);
		uint32 Magic = 0x57505247, CRC = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
		int32 Envelope = 1, Size = Payload.Num();
		Writer << Magic << Envelope << Size << CRC;
		Writer.Serialize(Payload.GetData(), Size);
		const FString Slot = FString::Printf(TEXT("RuneLegacySchema%d"), Schema);
		if (!UGameplayStatics::SaveDataToSlot(Bytes, Slot + TEXT("_1"), 0))
			return false;
		int64 Revision = 0;
		return FWProgressionSaveStore::Load(Slot, State, Revision, Error) && Revision == 7;
	}

	/** 별도 UserDir의 실제 보상/미션/거점/UI를 한 흐름으로 검사한다. 전투 난이도 합격과 구분한다. */
	class FWPermanentRuneFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWPermanentRuneFlow(FAutomationTestBase* InTest) : Test(InTest) {}
		virtual ~FWPermanentRuneFlow() override { FWProgressionSaveStore::bFailSavesForTests = false; }
		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Permanent rune flow timeout stage=%d cycle=%d"), Stage, Cycle));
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
			auto* Inventory = Player->FindComponentByClass<UWInventoryComponent>();
			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			if (!Inventory || !Skills)
				return false;
			auto Next = [&](int32 Value) { Stage = Value; NextAction = Now + 0.35; };
			auto CheckEffect = [&](bool bExpected, const TCHAR* Label)
			{
				const auto* Ability = Skills->FindAbilityInCircle(TEXT("Circle.1"));
				if (!Test->TestNotNull(TEXT("Actual circle ability"), Ability))
					return;
				const auto Mods = Inventory->GetStatModifiers(Ability->GetAbilityId(), Ability->GetAbilityTags(),
					Ability->GetSupportedStats(), Ability->GetSupportedModifierFeatures());
				Test->TestEqual(Label, WAbilityStats::Resolve(EWAbilityStat::Suppression, 25, Mods), bExpected ? 50.0f : 25.0f);
				Test->TestTrue(TEXT("Missing actual supported stat excludes all modifiers"),
					Inventory->GetStatModifiers(Ability->GetAbilityId(), Ability->GetAbilityTags(), {}, {}).IsEmpty());
			};
			if (FParse::Param(FCommandLine::Get(), TEXT("PermanentRuneResume")))
			{
				if (Stage == 0)
				{
					Test->TestEqual(TEXT("Fresh process restores one permanent rune"), Profile->GetState().PermanentRunes.Num(), 1);
					if (Profile->GetState().PermanentRunes.IsEmpty())
						return true;
					const auto& Saved = Profile->GetState().PermanentRunes.CreateConstIterator().Value();
					Test->TestEqual(TEXT("Fresh process restores socket"), Saved.SlotId, FName(TEXT("Circle.1.Socket.1")));
					Test->TestEqual(TEXT("Fresh process preserves spent material balance"), Profile->GetState().RuneMaterials.FindRef(PermanentFlowMaterialId), int64(0));
					Test->TestFalse(TEXT("Fresh process does not repay settled receipts"), Profile->HasPendingMaterials());
					CheckEffect(true, TEXT("Fresh process runtime effect restored"));
					PC->GetHUD()->FindComponentByClass<UWInventoryUIBridge>()->ToggleInventory();
					Next(8);
					return false;
				}
				auto* Screen = RuneFlowScreen<UWInventoryWidget>(World);
				if (!Screen)
					return false;
				if (Stage == 8)
				{
					auto* Socket = Cast<UWItemSlotWidget>(Screen->GetWidgetFromName(TEXT("Socket_Circle_1_Socket_1")));
					if (!Test->TestNotNull(TEXT("Named Designer socket receives shared snapshot"), Socket))
						return true;
					const auto Id = Profile->GetState().PermanentRunes.CreateConstIterator().Key();
					auto Forward = [&](FName Target)
					{
						const auto View = Inventory->GetSnapshot();
						const auto* Current = View.Slots.FindByPredicate([Id](const auto& Value) { return Value.Drag.ItemId == Id; });
						if (!Current)
							return;
						auto Request = Current->Drag;
						Request.TargetSlotId = Target;
						Socket->OnMoveRequested.Broadcast(Request);
					};
					Forward(TEXT("Bag.01"));
					Test->TestEqual(TEXT("Designer socket forwards existing unequip request"), Profile->GetState().PermanentRunes[Id].SlotId, FName(TEXT("Bag.01")));
					CheckEffect(false, TEXT("Designer unequip removes effect"));
					Forward(TEXT("Circle.1.Socket.1"));
					Test->TestEqual(TEXT("Designer socket forwards existing equip request once"), Profile->GetState().PermanentRunes[Id].SlotId, FName(TEXT("Circle.1.Socket.1")));
					CheckEffect(true, TEXT("Designer reequip restores effect"));
					if (FParse::Param(FCommandLine::Get(), TEXT("PermanentRuneScreenshot")))
						FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/PermanentRuneInventory.png"), true, false);
					Next(9);
					return false;
				}
				return true;
			}
			if (Stage == 0)
			{
				auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station)
					return false;
				if (Cycle == 0)
				{
					Test->TestTrue(TEXT("Isolated clean profile"), Profile->GetState().PermanentRunes.IsEmpty());
					Test->TestEqual(TEXT("Craft rejects absent material"), Profile->TryCraftRune(Profile->GetOwnerId(), Profile->GetRevision(), PermanentFlowRecipeId), EWProgressionResult::InsufficientMaterials);
					Test->TestEqual(TEXT("Wrong owner cannot craft"), Profile->TryCraftRune(FGuid::NewGuid(), Profile->GetRevision(), PermanentFlowRecipeId), EWProgressionResult::StaleRequest);
					CurrencyBefore = Profile->GetState().Currency;
				}
				else
				{
					Test->TestEqual(TEXT("Failure does not grant currency"), Profile->GetState().Currency, CurrencyBefore);
					Test->TestTrue(TEXT("Failure has no success receipt"), !Profile->GetState().RewardReceipts.Contains(FailedAttempt));
				}
				if (!Test->TestTrue(TEXT("First mission offer selected"), Station->SelectMission(TEXT("Mission_FirstCourtyard"))) ||
					!Test->TestTrue(TEXT("Station departure uses existing gate"), Station->TryStartSelectedMission()))
					return true;
				Next(1);
			}
			else if (Stage == 1)
			{
				auto* State = World->GetGameState<AWMissionGameState>();
				if (!State || State->GetPhase() != EWMissionPhase::InProgress)
					return false;
				Attempt = State->GetAttemptId();
				TActorIterator<AWRescueTarget> Rescue(World);
				if (!Test->TestTrue(TEXT("Saved rescue exists"), !!Rescue))
					return true;
				Player->SetActorLocation(Rescue->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("Registered rescue interaction"), Rescue->TryInteract(Player));
				// 구조 선행 조건을 다음 틱에서 연 뒤 실제 사망 이벤트를 발생시킨다.
				Next(10);
			}
			else if (Stage == 10)
			{
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
					UGameplayStatics::ApplyDamage(*It, 100000, PC, Player, nullptr);
				TActorIterator<AWRuneRewardPickup> Reward(World);
				if (!Test->TestTrue(TEXT("Elite death creates saved reward"), !!Reward))
					return true;
				RewardActor = *Reward;
				RewardGuid = Reward->GetRewardId();
				Test->TestEqual(TEXT("First mission routes to one raw material"), Reward->GetCandidates().Num(), 1);
				Test->TestTrue(TEXT("Raw candidate comes from new data"), Reward->GetCandidates().Contains(PermanentFlowMaterialId));
				Player->SetActorLocation(Reward->GetActorLocation() + FVector(-100, 0, 70), false, nullptr, ETeleportType::TeleportPhysics);
				auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
				Input->InjectInputForAction(PC->InteractionAction, FInputActionValue(true), {}, {});
				Next(2);
			}
			else if (Stage == 2)
			{
				auto* Screen = RuneFlowScreen<UWRuneRewardWidget>(World);
				if (!Screen)
					return false;
				if (!bReopened)
				{
					Screen->RequestClose();
					Test->TestTrue(TEXT("Closing and reopening preserves raw choice"), RewardActor.IsValid() && RewardActor->TryInteract(Player));
					bReopened = true;
					Next(2);
					return false;
				}
				auto* List = Cast<UPanelWidget>(Screen->GetWidgetFromName(TEXT("CandidateList")));
				if (!Test->TestTrue(TEXT("Saved Designer shows one raw card"), List && List->GetChildrenCount() == 1))
					return true;
				auto* Card = Cast<UUserWidget>(List->GetChildAt(0));
				auto* Button = Cast<UButton>(Card->GetWidgetFromName(TEXT("ChooseButton")));
				if (!Test->TestNotNull(TEXT("Saved choice button"), Button))
					return true;
				Button->OnClicked.Broadcast();
				Test->TestEqual(TEXT("Choice records one pending raw material"), Inventory->GetRecoveredMaterials().FindRef(PermanentFlowMaterialId), int64(1));
				Test->TestFalse(TEXT("Duplicate reward GUID cannot recover twice"), Inventory->TryRecoverMaterial(PermanentFlowMaterialId, Attempt, RewardGuid));
				Test->TestTrue(TEXT("Choice does not grant permanent material early"), Profile->GetState().RuneMaterials.IsEmpty());
				Test->TestEqual(TEXT("Mission rejects crafting"), Profile->TryCraftRune(Profile->GetOwnerId(), Profile->GetRevision(), PermanentFlowRecipeId), EWProgressionResult::Unavailable);
				if (Cycle == 0)
				{
					FailedAttempt = Attempt;
					TActorIterator<AWCombatTarget> Hostile(World);
					if (!Test->TestTrue(TEXT("Failure source is an actual hostile"), !!Hostile))
					    return true;
					UGameplayStatics::ApplyDamage(Player, 100000, nullptr, *Hostile, nullptr);
					Test->TestTrue(TEXT("Death discards recovered raw material"), Inventory->GetRecoveredMaterials().IsEmpty());
					Test->TestTrue(TEXT("Failure uses existing station return"), World->GetAuthGameMode<AWMissionGameMode>()->TryReturnToStation(PC));
					Cycle = 1;
					bReopened = false;
					Next(0);
				}
				else
					Next(3);
			}
			else if (Stage == 3)
			{
				auto* State = World->GetGameState<AWMissionGameState>();
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				if (!State || !Exit || !State->IsExtractionAvailable())
					return false;
				Player->SetActorLocation(Exit->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				FWProgressionSaveStore::bFailSavesForTests = true;
				Test->TestFalse(TEXT("Extraction save failure rejects result"), Exit->TryInteract(Player));
				Test->TestTrue(TEXT("Failed extraction keeps raw material and pending attempt"), !State->HasResult() && Inventory->GetRecoveredMaterials().FindRef(PermanentFlowMaterialId) == 1);
				Test->TestFalse(TEXT("Failed extraction creates no receipt"), Profile->GetState().RewardReceipts.Contains(Attempt));
				FWProgressionSaveStore::bFailSavesForTests = false;
				Test->TestTrue(TEXT("Same extraction retries successfully"), Exit->TryInteract(Player));
				Test->TestTrue(TEXT("Success records durable unsettled material receipt"), Profile->HasPendingMaterials());
				FWMissionResult Result = State->GetResult();
				int64 Granted = 0;
				Test->TestEqual(TEXT("Same success receipt is idempotent"), Profile->TryRewardSuccess(Result,
					Profile->GetState().RewardReceipts[Attempt].BaseAmount, Granted, {{PermanentFlowMaterialId, 1}}), EWProgressionResult::AlreadyRewarded);
				Test->TestEqual(TEXT("Duplicate returns original currency reward"), Granted, Result.CurrencyReward);
				Test->TestEqual(TEXT("Altered material receipt rejected"), Profile->TryRewardSuccess(Result,
					Profile->GetState().RewardReceipts[Attempt].BaseAmount, Granted, {{PermanentFlowMaterialId, 2}}), EWProgressionResult::InvalidReward);
				Test->TestTrue(TEXT("Result clears attempt-only material state"), Inventory->GetRecoveredMaterials().IsEmpty());
				FWProgressionSaveStore::bFailSavesForTests = true;
				Next(4);
			}
			else if (Stage == 4)
			{
				auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station)
					return false;
				Test->TestTrue(TEXT("Station retains unsettled receipt after save failure"), Profile->HasPendingMaterials() && Profile->GetState().RuneMaterials.IsEmpty());
				Station->SelectMission(TEXT("Mission_FirstCourtyard"));
				Test->TestFalse(TEXT("Unsettled material blocks next departure"), Station->TryStartSelectedMission());
				PC->GetHUD()->FindComponentByClass<UWInventoryUIBridge>()->ToggleInventory();
				Next(5);
			}
			else if (Stage == 5)
			{
				auto* Screen = RuneFlowScreen<UWInventoryWidget>(World);
				if (!Screen || !Screen->GetCraftingPanel())
					return false;
				auto* Panel = Screen->GetCraftingPanel();
				auto* Settle = Cast<UButton>(Panel->GetWidgetFromName(TEXT("SettleButton")));
				if (!Test->TestNotNull(TEXT("Designer settlement retry button"), Settle))
					return true;
				FWProgressionSaveStore::bFailSavesForTests = false;
				Settle->OnClicked.Broadcast();
				Test->TestFalse(TEXT("Successful settlement consumes receipt"), Profile->HasPendingMaterials());
				Test->TestEqual(TEXT("Station grants exactly one material"), Profile->GetState().RuneMaterials.FindRef(PermanentFlowMaterialId), int64(1));
				Test->TestEqual(TEXT("Repeated settlement cannot grant twice"), Profile->TrySettleMaterials(), EWProgressionResult::AlreadyRewarded);
				const auto Request = WBuildRuneCraftingView(PC).Recipes[0].Request;
				FWProgressionSaveStore::bFailSavesForTests = true;
				Test->TestEqual(TEXT("Craft save failure reported"), Profile->TryCraftRune(Request.OwnerId, Request.Revision, Request.RecipeId), EWProgressionResult::SaveFailed);
				Test->TestTrue(TEXT("Failed craft consumes/grants nothing"), Profile->GetState().RuneMaterials.FindRef(PermanentFlowMaterialId) == 1 && Profile->GetState().PermanentRunes.IsEmpty());
				FWProgressionSaveStore::bFailSavesForTests = false;
				auto* List = Cast<UPanelWidget>(Panel->GetWidgetFromName(TEXT("RecipeList")));
				auto* Card = List && List->GetChildrenCount() ? Cast<UUserWidget>(List->GetChildAt(0)) : nullptr;
				auto* Craft = Card ? Cast<UButton>(Card->GetWidgetFromName(TEXT("CraftButton"))) : nullptr;
				if (!Test->TestNotNull(TEXT("Saved Designer crafting button"), Craft))
					return true;
				Craft->OnClicked.Broadcast();
				Test->TestTrue(TEXT("Designer craft atomically spends one and grants one"), Profile->GetState().RuneMaterials.IsEmpty() && Profile->GetState().PermanentRunes.Num() == 1);
				if (Profile->GetState().PermanentRunes.IsEmpty())
					return true;
				Test->TestEqual(TEXT("Old crafting request cannot double spend"), Profile->TryCraftRune(Request.OwnerId, Request.Revision, Request.RecipeId), EWProgressionResult::StaleRequest);
				RuneGuid = Profile->GetState().PermanentRunes.CreateConstIterator().Key();
				FWProgressionSaveStore::bFailSavesForTests = true;
				Test->TestFalse(TEXT("Move save failure rejected"), MoveRune(Inventory, RuneGuid, TEXT("Circle.1.Socket.1")));
				Test->TestEqual(TEXT("Move failure keeps saved bag location"), Profile->GetState().PermanentRunes[RuneGuid].SlotId, FName(TEXT("Bag.01")));
				FWProgressionSaveStore::bFailSavesForTests = false;
				Test->TestTrue(TEXT("Same move can retry and persist socket"), MoveRune(Inventory, RuneGuid, TEXT("Circle.1.Socket.1")));
				CheckEffect(true, TEXT("Same circle base bolt gets permanent modifier"));
				Test->TestTrue(TEXT("Other circle accepts item but does not strengthen bolt"), MoveRune(Inventory, RuneGuid, TEXT("Circle.2.Socket.1")));
				CheckEffect(false, TEXT("Different circle excludes modifier"));
				Test->TestTrue(TEXT("Unequip saves to original empty bag"), MoveRune(Inventory, RuneGuid, TEXT("Bag.01")));
				CheckEffect(false, TEXT("Stored rune has no effect"));
				Test->TestTrue(TEXT("Reequip saves socket again"), MoveRune(Inventory, RuneGuid, TEXT("Circle.1.Socket.1")));
				const auto* Variants = GetDefault<UWSpellVariantSettings>()->DefinitionTable.LoadSynchronous();
				Skills->ApplyMissionVariant(*Variants->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Homing"), TEXT("Test")));
				CheckEffect(true, TEXT("Actual homing execution remains projectile compatible"));
				Skills->ClearMissionVariants();
				Skills->ApplyMissionVariant(*Variants->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Channel"), TEXT("Test")));
				CheckEffect(false, TEXT("Actual channel execution excludes projectile-only rune"));
				Skills->ClearMissionVariants();
				const auto& ScoutDefinition = Profile->GetLoadoutRules().GetBasicSkills()[TEXT("Strategy.Scout")];
				const auto* Scout = Skills->FindAbility(ScoutDefinition.AbilityClass.LoadSynchronous()->GetDefaultObject<UWAbility>()->GetAbilityId());
				Test->TestTrue(TEXT("Scout remains outside all circles and receives no rune effects"), Scout &&
					Skills->FindCircleForAbility(Scout->GetAbilityId()).IsNone() && Inventory->GetStatModifiers(Scout->GetAbilityId(),
					Scout->GetAbilityTags(), Scout->GetSupportedStats(), Scout->GetSupportedModifierFeatures()).IsEmpty());
				if (FParse::Param(FCommandLine::Get(), TEXT("PermanentRuneScreenshot")))
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / TEXT("Saved/PermanentRuneInventory.png"), true, false);
				Next(6);
			}
			else if (Stage == 6)
			{
				if (auto* Screen = RuneFlowScreen<UWInventoryWidget>(World))
					Screen->RequestClose();
				auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Test->TestTrue(TEXT("Settled profile can depart again"), Station && Station->TryStartSelectedMission()))
					return true;
				Next(7);
			}
			else if (Stage == 7)
			{
				auto* State = World->GetGameState<AWMissionGameState>();
				if (!State || State->GetPhase() != EWMissionPhase::InProgress)
					return false;
				Test->TestTrue(TEXT("New mission restores same owned rune ID and socket"), Profile->GetState().PermanentRunes.Contains(RuneGuid) &&
					Profile->GetState().PermanentRunes[RuneGuid].SlotId == TEXT("Circle.1.Socket.1"));
				CheckEffect(true, TEXT("Next deployment retains actual effect"));
				Test->TestFalse(TEXT("Mission cannot move permanent rune"), MoveRune(Inventory, RuneGuid, TEXT("Bag.01")));
				Test->TestTrue(TEXT("New attempt has no old recovered raw material"), Inventory->GetRecoveredMaterials().IsEmpty());
				FWProgressionState Reloaded;
				int64 Revision = 0;
				FString Error;
				Test->TestTrue(TEXT("Saved bank reload succeeds"), FWProgressionSaveStore::Load(TEXT("PlayerProgression_0"), Reloaded, Revision, Error));
				Test->TestTrue(TEXT("Disk preserves currency/basic layout/receipts/rune ID"), Reloaded.Currency == Profile->GetState().Currency &&
					Reloaded.CircleNodes.OrderIndependentCompareEqual(Profile->GetState().CircleNodes) && Reloaded.RewardReceipts.Contains(Attempt) && Reloaded.PermanentRunes.Contains(RuneGuid));
				return true;
			}
			return false;
		}
	private:
		FAutomationTestBase* Test;
		int32 Stage = 0;
		int32 Cycle = 0;
		bool bReopened = false;
		FGuid Attempt;
		FGuid FailedAttempt;
		FGuid RewardGuid;
		FGuid RuneGuid;
		int64 CurrencyBefore = 0;
		TWeakObjectPtr<AWRuneRewardPickup> RewardActor;
		double NextAction = 0;
		double Deadline = FPlatformTime::Seconds() + 240;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWPermanentRuneFlowTest, "ProjectW.Runes.PermanentFlow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWPermanentRuneFlowTest::RunTest(const FString& Parameters)
{
	FString ValidationUserDir;
	const FString AllowedRoot = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved/PermanentRuneValidation"));
	const bool bIsolated = FParse::Value(FCommandLine::Get(), TEXT("UserDir="), ValidationUserDir) &&
		FPaths::ConvertRelativePathToFull(ValidationUserDir).Equals(AllowedRoot, ESearchCase::IgnoreCase);
	if (!bIsolated || !FParse::Param(FCommandLine::Get(), TEXT("PermanentRuneValidation")))
	{
		AddError(TEXT("Requires -PermanentRuneValidation and an isolated -UserDir"));
		return false;
	}
	if (!FParse::Param(FCommandLine::Get(), TEXT("PermanentRuneResume")))
	{
		AddExpectedError(TEXT("Injected progression save failure"), EAutomationExpectedErrorFlags::Contains, 0);
		FWRuneCraftingRules Rules;
		FString Error;
		if (!TestTrue(TEXT("Saved crafting definitions validate"), Rules.Initialize(Error)))
			return false;
		FWProgressionState Candidate;
		Candidate.Currency = 317;
		Candidate.LoadoutVersion = 2;
		Candidate.CircleNodes.Add(TEXT("Circle.1"), TEXT("Fire.BasicBolt"));
		Candidate.HotbarNodes.Add(TEXT("Hotbar.1"), TEXT("Fire.BasicBolt"));
		FWProgressionRewardReceipt OldReceipt;
		OldReceipt.MissionId = TEXT("LegacyMission");
		OldReceipt.BaseAmount = OldReceipt.GrantedAmount = 17;
		const FGuid OldAttempt = FGuid::NewGuid();
		Candidate.RewardReceipts.Add(OldAttempt, OldReceipt);
		for (int32 Schema : {1, 2})
		{
			auto Loaded = Candidate;
			TestTrue(TEXT("Older schema remains readable"), LegacyFixture(Schema, Loaded, Error));
			TestTrue(TEXT("Older schema currency/basic/receipt preserved; new inventory empty"), Loaded.Currency == 317 &&
				Loaded.CircleNodes.OrderIndependentCompareEqual(Candidate.CircleNodes) && Loaded.HotbarNodes.OrderIndependentCompareEqual(Candidate.HotbarNodes) &&
				Loaded.RewardReceipts.Contains(OldAttempt) && Loaded.PermanentRunes.IsEmpty() && Loaded.RuneMaterials.IsEmpty());
		}
		Candidate.RuneMaterials.Add(PermanentFlowMaterialId, 1);
		for (int32 Index = 1; Index <= 6; ++Index)
		{
			FWPermanentRune Rune;
			Rune.DefinitionId = PermanentFlowRuneId;
			Rune.SlotId = FName(*FString::Printf(TEXT("Bag.%02d"), Index));
			Candidate.PermanentRunes.Add(FGuid::NewGuid(), Rune);
		}
		TestEqual(TEXT("Full storage rejects craft without spend"), Rules.Craft(Candidate, PermanentFlowRecipeId), EWProgressionResult::InventoryFull);
		TestEqual(TEXT("Full storage preserves material balance"), Candidate.RuneMaterials.FindRef(PermanentFlowMaterialId), int64(1));
		TestFalse(TEXT("Unknown or nonpositive material invalid"), Rules.ValidateMaterials({{PermanentFlowMaterialId, 0}}));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWPermanentRuneFlow(this));
	return true;
}
#endif
