// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Progression/WSkillTreeRules.h"
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_FirstAid.h"
#include "ProjectW/Systems/Progression/WProgressionSaveStore.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Melee.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_AllySupport.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Scout.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "Components/BoxComponent.h"
#include "WSkillTestWorld.h"

// 화면에서 재현하기 어려운 영구 거래 불변식만 한 검사에서 확인한다. 플레이 검증을 대체하지 않는다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWSkillTreeTransactionTest, "ProjectW.SkillTree.Transactions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWSkillTreeTransactionTest::RunTest(const FString& Parameters)
{
	auto* Table = NewObject<UDataTable>();
	Table->RowStruct = FWSkillTreeNode::StaticStruct();
	auto* Active = NewObject<UWLearnAbilityEffect>();
	Active->AbilityClass = UWAbility_FirstAid::StaticClass();
	auto* Passive = NewObject<UWFirstAidBonusEffect>();
	Passive->HealingBonus = 15;
	auto* Strategy = NewObject<UWMissionCurrencyBonusEffect>();
	Strategy->BonusBasisPoints = 1000;
	FWSkillTreeNode Aid;
	Aid.NodeId = TEXT("Aid");
	Aid.Cost = 20;
	Aid.Effect = Active;
	FWSkillTreeNode Boost;
	Boost.NodeId = TEXT("Boost");
	Boost.Cost = 30;
	Boost.Prerequisites = { Aid.NodeId };
	Boost.Effect = Passive;
	FWSkillTreeNode Supply;
	Supply.NodeId = TEXT("Supply");
	Supply.Cost = 25;
	Supply.Effect = Strategy;
	Table->AddRow(Aid.NodeId, Aid);
	Table->AddRow(Boost.NodeId, Boost);
	Table->AddRow(Supply.NodeId, Supply);
	FWSkillTreeNode Starter;
	Starter.NodeId = TEXT("Starter");
	Starter.Effect = Active;
	Starter.bInitiallyLearned = true;
	Table->AddRow(Starter.NodeId, Starter);
	FWSkillTreeRules Rules;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("Valid complete graph"), Rules.Initialize(Table, Errors)))
		return false;
	FWProgressionState State;
	FWProgressionState Fresh;
	TestTrue(TEXT("Starter skill granted"), Rules.AddInitialNodes(Fresh));
	TestTrue(TEXT("Starter preserves zero currency"), Fresh.Currency == 0 && Fresh.LearnedNodes.Contains(Starter.NodeId));
	TestFalse(TEXT("Starter grant is idempotent"), Rules.AddInitialNodes(Fresh));
	TestEqual(TEXT("No funds rejects"), Rules.Purchase(State, Aid.NodeId), EWProgressionResult::InsufficientCurrency);
	TestTrue(TEXT("Rejected purchase leaves balance and learned set"), State.Currency == 0 && State.LearnedNodes.IsEmpty());
	TestEqual(TEXT("Unknown ID rejects"), Rules.Purchase(State, TEXT("Absent")), EWProgressionResult::UnknownNode);
	const FGuid First = FGuid::NewGuid();
	int64 Granted = 0;
	TestEqual(TEXT("Success award"), Rules.Reward(State, First, TEXT("Mission"), 100, Granted), EWProgressionResult::Accepted);
	TestEqual(TEXT("Initial award amount"), Granted, int64(100));
	TestEqual(TEXT("Same attempt only once"), Rules.Reward(State, First, TEXT("Mission"), 100, Granted), EWProgressionResult::AlreadyRewarded);
	TestEqual(TEXT("Duplicate preserves balance"), State.Currency, int64(100));
	TestEqual(TEXT("Conflicting receipt rejects"), Rules.Reward(State, First, TEXT("OtherMission"), 100, Granted), EWProgressionResult::InvalidReward);
	TestEqual(TEXT("Prerequisite rejects"), Rules.Purchase(State, Boost.NodeId), EWProgressionResult::MissingPrerequisite);
	TestEqual(TEXT("Buy active"), Rules.Purchase(State, Aid.NodeId), EWProgressionResult::Accepted);
	TestEqual(TEXT("Buy once"), Rules.Purchase(State, Aid.NodeId), EWProgressionResult::AlreadyLearned);
	TestEqual(TEXT("Buy upgrade"), Rules.Purchase(State, Boost.NodeId), EWProgressionResult::Accepted);
	TestEqual(TEXT("Real first aid passive value"), Rules.GetBenefits(State).FirstAidBonus, 15.0f);
	const FGuid RequestOwner = FGuid::NewGuid();
	FWLearnedSkillDrag Drag;
	Drag.OwnerId = RequestOwner;
	Drag.Revision = 17;
	Drag.NodeId = Aid.NodeId;
	TestEqual(TEXT("Learned active can drop into matching slot"), Rules.Equip(State, Drag, RequestOwner, 17, EWAbilitySlot::SpecialAttack), EWProgressionResult::Accepted);
	TestEqual(TEXT("Incompatible slot rejects"), Rules.Equip(State, Drag, RequestOwner, 17, EWAbilitySlot::BasicAttack), EWProgressionResult::WrongSlot);
	TestEqual(TEXT("Old drag rejects"), Rules.Equip(State, Drag, RequestOwner, 18, EWAbilitySlot::SpecialAttack), EWProgressionResult::StaleRequest);
	TestEqual(TEXT("Other owner rejects"), Rules.Equip(State, Drag, FGuid::NewGuid(), 17, EWAbilitySlot::SpecialAttack), EWProgressionResult::StaleRequest);
	TestTrue(TEXT("Rejected drops preserve equipment"), State.EquippedNodes.Num() == 1 && State.EquippedNodes.FindRef(EWAbilitySlot::SpecialAttack) == Aid.NodeId);
	Drag.NodeId = Boost.NodeId;
	TestEqual(TEXT("Passive cannot equip"), Rules.Equip(State, Drag, RequestOwner, 17, EWAbilitySlot::SpecialAttack), EWProgressionResult::UnknownNode);
	Drag.NodeId = Supply.NodeId;
	TestEqual(TEXT("Unlearned node cannot equip"), Rules.Equip(State, Drag, RequestOwner, 17, EWAbilitySlot::SpecialAttack), EWProgressionResult::NotLearned);
	TestEqual(TEXT("Buy currency passive"), Rules.Purchase(State, Supply.NodeId), EWProgressionResult::Accepted);
	TestEqual(TEXT("Later reward bonus"), Rules.Reward(State, FGuid::NewGuid(), TEXT("Mission"), 101, Granted), EWProgressionResult::Accepted);
	TestEqual(TEXT("Integer reward rounding"), Granted, int64(111));
	TestEqual(TEXT("New passive does not recompute old receipt"), Rules.Reward(State, First, TEXT("Mission"), 100, Granted), EWProgressionResult::AlreadyRewarded);
	TestEqual(TEXT("Old receipt amount"), Granted, int64(100));
	TestEqual(TEXT("All transactions balance"), State.Currency, int64(136));
	auto Overflow = State;
	Overflow.Currency = MAX_int64;
	TestEqual(TEXT("Balance overflow rejects"), Rules.Reward(Overflow, FGuid::NewGuid(), TEXT("Mission"), 1, Granted), EWProgressionResult::Overflow);
	TestTrue(TEXT("Overflow leaves complete state"), Overflow.Currency == MAX_int64 && Overflow.RewardReceipts.Num() == 2);
	TestEqual(TEXT("Intermediate overflow rejects"), Rules.Reward(State, FGuid::NewGuid(), TEXT("Mission"), MAX_int64, Granted), EWProgressionResult::Overflow);

	// 실제 데이터와 같은 API에서 누락 참조와 순환 경로가 드러나는지 검사한다.
	Aid.Prerequisites = { TEXT("Missing") };
	Table->AddRow(Aid.NodeId, Aid);
	TestFalse(TEXT("Missing reference invalidates entire tree"), Rules.Initialize(Table, Errors));
	TestTrue(TEXT("Missing ID is diagnosed"), FString::Join(Errors, TEXT(" ")).Contains(TEXT("Missing")));
	Aid.Prerequisites = { Boost.NodeId };
	Table->AddRow(Aid.NodeId, Aid);
	TestFalse(TEXT("Cycle invalidates entire tree"), Rules.Initialize(Table, Errors));
	TestTrue(TEXT("Cycle path contains both IDs"), FString::Join(Errors, TEXT(" ")).Contains(TEXT("Aid")) &&
		FString::Join(Errors, TEXT(" ")).Contains(TEXT("Boost")));
	Aid.Prerequisites.Empty();
	Table->AddRow(Aid.NodeId, Aid);
	TestTrue(TEXT("Definitions restored"), Rules.Initialize(Table, Errors));
	FString Error;
	TestTrue(TEXT("State remains valid"), Rules.ValidateState(State, Error));

	// GUID 전용 테스트 슬롯만 쓴다. 사용자 진행 슬롯은 읽거나 수정하지 않는다.
	const FString SlotName = TEXT("SkillTreeTransactionTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TestTrue(TEXT("Save whole aggregate"), FWProgressionSaveStore::Save(SlotName, State, 1, Error));
	FWProgressionState Loaded;
	int64 Revision = 0;
	TestTrue(TEXT("Reload aggregate"), FWProgressionSaveStore::Load(SlotName, Loaded, Revision, Error));
	TestTrue(TEXT("Currency, learning, equipment, receipts travel together"), Revision == 1 && Loaded.Currency == 136 &&
		Loaded.LearnedNodes.Num() == 3 && Loaded.EquippedNodes.FindRef(EWAbilitySlot::SpecialAttack) == Aid.NodeId && Loaded.RewardReceipts.Num() == 2);
	const FString Blocker = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), SlotName + TEXT("_0.sav")));
	IFileManager::Get().MakeDirectory(*Blocker, true);
	Loaded.Currency = 999;
	TestFalse(TEXT("Failed save rejects candidate"), FWProgressionSaveStore::Save(SlotName, Loaded, 2, Error));
	TestTrue(TEXT("Previous full aggregate survives failed save"), FWProgressionSaveStore::Load(SlotName, Loaded, Revision, Error) && Revision == 1 && Loaded.Currency == 136);
	IFileManager::Get().DeleteDirectory(*Blocker, false, false);
	Loaded.Currency = 135;
	TestTrue(TEXT("Second bank commit"), FWProgressionSaveStore::Save(SlotName, Loaded, 2, Error));
	TestTrue(TEXT("Latest bank loads"), FWProgressionSaveStore::Load(SlotName, Loaded, Revision, Error) && Revision == 2 && Loaded.Currency == 135);
	const TArray<uint8> Torn = { 1, 2, 3 };
	UGameplayStatics::SaveDataToSlot(Torn, SlotName + TEXT("_0"), 0);
	TestTrue(TEXT("Torn newest file recovers previous complete record"), FWProgressionSaveStore::Load(SlotName, Loaded, Revision, Error) && Revision == 1 && Loaded.Currency == 136);
	UGameplayStatics::DeleteGameInSlot(SlotName + TEXT("_0"), 0);
	UGameplayStatics::DeleteGameInSlot(SlotName + TEXT("_1"), 0);

	// 실제 슬롯·타이머·충돌·체력 경로로 플레이어의 무대상 방향 공격과 기존 AI 요청을 함께 확인한다.
	FWSkillTestWorld Combat;
	UWSkillComponent* Skills = Combat.AddSkills(UWAbility_Melee::StaticClass());
	AActor* Attacker = Skills->GetOwner();
	auto* AttackerTeam = NewObject<UWCombatTeamComponent>(Attacker);
	Attacker->AddInstanceComponent(AttackerTeam);
	AttackerTeam->RegisterComponent();
	AActor* Target = Combat.World->SpawnActor<AActor>();
	auto* Body = NewObject<USphereComponent>(Target);
	Target->AddInstanceComponent(Body);
	Target->SetRootComponent(Body);
	Body->InitSphereRadius(20);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->RegisterComponent();
	Target->SetActorLocation(FVector(120, 0, 100));
	auto* TargetTeam = NewObject<UWCombatTeamComponent>(Target);
	Target->AddInstanceComponent(TargetTeam);
	TargetTeam->TeamId = 2;
	TargetTeam->HostileTeamIds = { 1 };
	TargetTeam->RegisterComponent();
	auto* Health = NewObject<UWHealthComponent>(Target);
	Target->AddInstanceComponent(Health);
	Health->RegisterComponent();
	TestTrue(TEXT("Player directional melee starts without explicit target"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	Combat.Advance(0.9f);
	TestEqual(TEXT("Directional melee deals real damage once"), Health->GetHealth(), 80.0f);
	Combat.Advance(1.5f);
	Target->SetActorLocation(FVector(-120, 0, 100));
	TestTrue(TEXT("Empty forward swing is allowed"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	Combat.Advance(0.9f);
	TestEqual(TEXT("Target behind cone is not hit"), Health->GetHealth(), 80.0f);
	TestTrue(TEXT("Miss still starts cooldown"), Skills->GetCooldownRemaining(TEXT("PrototypeMelee")) > 0);
	Combat.Advance(1.5f);
	Target->SetActorLocation(FVector(120, 0, 100));
	AActor* Wall = Combat.World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Wall);
	Wall->AddInstanceComponent(Box);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(8, 80, 80));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(60, 0, 100));
	TestTrue(TEXT("Wall does not prevent free swing"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	Combat.Advance(0.9f);
	TestEqual(TEXT("Melee cannot damage through wall"), Health->GetHealth(), 80.0f);
	Combat.Advance(1.5f);
	FWAbilityContext AIRequest;
	AIRequest.TargetActor = Target;
	AIRequest.AimDirection = FVector::ForwardVector;
	TestEqual(TEXT("AI explicit target still checks wall"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, AIRequest).Status, EWAbilityRequestStatus::CustomConditionFailed);
	Wall->Destroy();
	TestTrue(TEXT("AI explicit target still attacks"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, AIRequest).IsAccepted());
	Combat.Advance(0.9f);
	TestEqual(TEXT("AI path deals real damage"), Health->GetHealth(), 60.0f);
	// 저장된 실제 정의로 새 선행·준비 중 구매·구형 낙수격 저장의 보강을 함께 검증한다.
	auto* ShippedTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Progression/DT_SkillTree.DT_SkillTree"));
	FWSkillTreeRules Shipped;
	if (!TestTrue(TEXT("Saved rework graph valid"), Shipped.Initialize(ShippedTable, Errors)))
		return false;
	TestEqual(TEXT("Four branches contain twenty nodes"), Shipped.GetNodes().Num(), 20);
	FWProgressionState All;
	All.Currency = 10000;
	Shipped.AddInitialNodes(All);
	TestEqual(TEXT("Fresh progression only grants Water Bolt"), All.LearnedNodes.Num(), 1);
	for (int32 Pass = 0; Pass < 4; ++Pass)
		for (const auto& Entry : Shipped.GetNodes())
			if (Shipped.CanPurchase(All, Entry.Key) == EWProgressionResult::Accepted)
				Shipped.Purchase(All, Entry.Key);
	TestEqual(TEXT("Seventeen implemented nodes learn through purchase rules"), All.LearnedNodes.Num(), 17);
	const int64 BeforeBlocked = All.Currency;
	for (FName Id : { FName(TEXT("Strategy.LootSelection")), FName(TEXT("Strategy.Insight")), FName(TEXT("Strategy.Lessons")) })
		TestEqual(TEXT("Pending dependency cannot consume currency"), Shipped.Purchase(All, Id), EWProgressionResult::Unavailable);
	TestEqual(TEXT("Blocked requests preserve balance"), All.Currency, BeforeBlocked);
	TestEqual(TEXT("Ten real active definitions"), Shipped.GetBenefits(All).AbilitiesByNode.Num(), 10);
	TestTrue(TEXT("Permanent passives have actual parameters"), Shipped.GetBenefits(All).WetGroundSeconds > 0 &&
		Shipped.GetBenefits(All).FocusGainPerSecond > 0 && Shipped.GetBenefits(All).ComboDamageBonus > 0 &&
		Shipped.GetBenefits(All).RecoveryReduction > 0 && Shipped.GetBenefits(All).RescueSpeedBonus > 0);

	FWCircleLoadoutRules ShippedLoadout;
	TestTrue(TEXT("Saved circle/hotbar definitions valid"), ShippedLoadout.Initialize(
		LoadObject<UDataTable>(nullptr, TEXT("/Game/Items/Data/DT_Circles.DT_Circles")),
		LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Progression/DT_Hotbar.DT_Hotbar")), Shipped, Error));
	FWProgressionState NewProfile;
	Shipped.AddInitialNodes(NewProfile);
	ShippedLoadout.Migrate(NewProfile, Shipped, false);
	TestTrue(TEXT("New profile keeps only free bolt with empty second circle"), NewProfile.LearnedNodes.Num() == 1 &&
		NewProfile.CircleNodes.FindRef(TEXT("Circle.1")) == TEXT("Fire.BasicBolt") && !NewProfile.CircleNodes.Contains(TEXT("Circle.2")));
	FWProgressionState OldSlots;
	Shipped.AddInitialNodes(OldSlots);
	ShippedLoadout.Migrate(OldSlots, Shipped, true);
	TestTrue(TEXT("Existing legacy implicit WaterPulse stays equipped"), OldSlots.CircleNodes.FindRef(TEXT("Circle.2")) == TEXT("Fire.WaterPulse") &&
		Shipped.ValidateState(OldSlots, Error) && ShippedLoadout.Validate(OldSlots, Shipped, Error));
	FWProgressionState ExplicitChoice;
	ExplicitChoice.LearnedNodes = { TEXT("Melee.Strike"), TEXT("Rescue.FirstAid") };
	ExplicitChoice.EquippedNodes.Add(EWAbilitySlot::BasicAttack, TEXT("Melee.Strike"));
	ExplicitChoice.EquippedNodes.Add(EWAbilitySlot::SpecialAttack, TEXT("Rescue.FirstAid"));
	Shipped.AddInitialNodes(ExplicitChoice);
	ShippedLoadout.Migrate(ExplicitChoice, Shipped, true);
	TestTrue(TEXT("Explicit legacy choices override defaults"), ExplicitChoice.CircleNodes.FindRef(TEXT("Circle.1")) == TEXT("Melee.Strike") &&
		ExplicitChoice.CircleNodes.FindRef(TEXT("Circle.2")) == TEXT("Rescue.FirstAid"));
	const FString LegacySlot = TEXT("SkillTreeReworkLegacy_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	FWProgressionState Legacy;
	Legacy.Currency = 275;
	Legacy.LearnedNodes = { TEXT("Fire.WaterPulse"), TEXT("Rescue.FirstAid") };
	Legacy.LoadoutVersion = 1;
	Legacy.CircleNodes.Add(TEXT("Circle.2"), TEXT("Fire.WaterPulse"));
	Legacy.HotbarNodes.Add(TEXT("Hotbar.2"), TEXT("Fire.WaterPulse"));
	Legacy.RewardReceipts = State.RewardReceipts;
	TestTrue(TEXT("Write isolated legacy fixture"), FWProgressionSaveStore::Save(LegacySlot, Legacy, 1, Error));
	TArray<uint8> OldBank;
	UGameplayStatics::LoadDataFromSlot(OldBank, LegacySlot + TEXT("_1"), 0);
	TestTrue(TEXT("Load old record before definition validation"), FWProgressionSaveStore::Load(LegacySlot, Loaded, Revision, Error));
	TestFalse(TEXT("New prerequisite detects missing starter"), Shipped.ValidateState(Loaded, Error));
	auto Prepared = Loaded;
	TestTrue(TEXT("Only initial node is supplemented"), Shipped.AddInitialNodes(Prepared));
	TestTrue(TEXT("Legacy WaterPulse valid after free starter supplementation"), Shipped.ValidateState(Prepared, Error));
	TestTrue(TEXT("Supplement preserves currency, previous learning, circles, hotbar, receipts"), Prepared.Currency == Legacy.Currency &&
		Prepared.LearnedNodes.Num() == 3 && Prepared.CircleNodes.OrderIndependentCompareEqual(Legacy.CircleNodes) &&
		Prepared.HotbarNodes.OrderIndependentCompareEqual(Legacy.HotbarNodes) && Prepared.RewardReceipts.Num() == Legacy.RewardReceipts.Num());
	TestTrue(TEXT("Commit supplemented copy in alternate bank"), FWProgressionSaveStore::Save(LegacySlot, Prepared, Revision + 1, Error));
	TArray<uint8> PreservedBank;
	UGameplayStatics::LoadDataFromSlot(PreservedBank, LegacySlot + TEXT("_1"), 0);
	TestTrue(TEXT("Original save bank bytes remain identical"), OldBank == PreservedBank);
	TestTrue(TEXT("Supplement survives reload"), FWProgressionSaveStore::Load(LegacySlot, Loaded, Revision, Error) &&
		Revision == 2 && Loaded.LearnedNodes.Contains(TEXT("Fire.WaterPulse")) && Loaded.LearnedNodes.Contains(TEXT("Fire.BasicBolt")));
	UGameplayStatics::DeleteGameInSlot(LegacySlot + TEXT("_0"), 0);
	UGameplayStatics::DeleteGameInSlot(LegacySlot + TEXT("_1"), 0);

	// 현 아군 AI와 같은 팀·체력 조합으로 지원 술법의 실제 효과와 종료를 검증한다.
	FWSkillTestWorld SupportWorld;
	auto* SupportSkills = SupportWorld.AddSkills(nullptr, UWAbility_AllySupport::StaticClass());
	AActor* SupportOwner = SupportSkills->GetOwner();
	auto* SupportTeam = NewObject<UWCombatTeamComponent>(SupportOwner);
	SupportOwner->AddInstanceComponent(SupportTeam);
	SupportTeam->RegisterComponent();
	auto SpawnReceiver = [&SupportWorld](uint8 TeamId, FVector Position)
	{
		AActor* Actor = SupportWorld.World->SpawnActor<AActor>();
		auto* Sphere = NewObject<USphereComponent>(Actor);
		Actor->AddInstanceComponent(Sphere);
		Actor->SetRootComponent(Sphere);
		Sphere->InitSphereRadius(20);
		Sphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Sphere->RegisterComponent();
		Actor->SetActorLocation(Position);
		auto* Team = NewObject<UWCombatTeamComponent>(Actor);
		Actor->AddInstanceComponent(Team);
		Team->TeamId = TeamId;
		Team->HostileTeamIds = TeamId == 1 ? TArray<uint8>{ 2 } : TArray<uint8>{ 1 };
		Team->RegisterComponent();
		auto* Health = NewObject<UWHealthComponent>(Actor);
		Actor->AddInstanceComponent(Health);
		Health->RegisterComponent();
		return Actor;
	};
	AActor* Ally = SpawnReceiver(1, FVector(0, 160, 100));
	AActor* Enemy = SpawnReceiver(2, FVector(120, 0, 100));
	auto* AllyHealth = Ally->FindComponentByClass<UWHealthComponent>();
	UGameplayStatics::ApplyDamage(Ally, 40, nullptr, Enemy, nullptr);
	TestTrue(TEXT("Ally aid uses common activation"), SupportSkills->TryActivateSlot(EWAbilitySlot::SpecialAttack, FVector::ForwardVector).IsAccepted());
	TestEqual(TEXT("Ally aid restores real health"), AllyHealth->GetHealth(), 85.0f);
	TestTrue(TEXT("Equip guard through common slot validator"), SupportSkills->TryEquipAbility(EWAbilitySlot::SpecialAttack, UWAbility_AllyGuard::StaticClass()));
	TestTrue(TEXT("Guard activation accepted"), SupportSkills->TryActivateSlot(EWAbilitySlot::SpecialAttack, FVector::ForwardVector).IsAccepted());
	UGameplayStatics::ApplyDamage(Ally, 20, nullptr, Enemy, nullptr);
	TestEqual(TEXT("Guard reduces actual incoming damage by thirty percent"), AllyHealth->GetHealth(), 71.0f);
	SupportWorld.Advance(5.1f);
	UGameplayStatics::ApplyDamage(Ally, 20, nullptr, Enemy, nullptr);
	TestEqual(TEXT("Protection expires without changing permanent health definition"), AllyHealth->GetHealth(), 51.0f);
	TestTrue(TEXT("Scout equips through common validator"), SupportSkills->TryEquipAbility(EWAbilitySlot::SpecialAttack, UWAbility_Scout::StaticClass()));
	TestTrue(TEXT("Equip saved Repel definition"), SupportSkills->TryEquipAbility(EWAbilitySlot::BasicAttack,
		Shipped.GetBenefits(All).AbilitiesByNode.FindRef(TEXT("Melee.Repel"))));
	TestTrue(TEXT("Repel attack accepted"), SupportSkills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	SupportWorld.Advance(0.85f);
	TestEqual(TEXT("Repel deals real melee damage"), Enemy->FindComponentByClass<UWHealthComponent>()->GetHealth(), 80.0f);
	TestTrue(TEXT("Repel moves a collidable receiver back"), Enemy->GetActorLocation().X > 120);
	TestEqual(TEXT("Recovery temporarily blocks an otherwise ready action"), SupportSkills->TryActivateSlot(EWAbilitySlot::SpecialAttack, FVector::ForwardVector).Status, EWAbilityRequestStatus::Unavailable);
	SupportWorld.Advance(0.5f);
	TestTrue(TEXT("Scout equips through common validator"), SupportSkills->TryEquipAbility(EWAbilitySlot::SpecialAttack, UWAbility_Scout::StaticClass()));
	TestTrue(TEXT("Scout begins common execution"), SupportSkills->TryActivateSlot(EWAbilitySlot::SpecialAttack, FVector::ForwardVector).IsAccepted());
	SupportSkills->SetSkillsEnabled(false);
	SupportWorld.Advance(0.2f);
	TestFalse(TEXT("Mission stop cancels Scout and timers"), SupportSkills->HasActiveAbility());
	SupportSkills->SetSkillsEnabled(true);
	AActor* SideEnemy = SpawnReceiver(2, FVector(120, 100, 100));
	TestTrue(TEXT("Sweep equips from saved tree"), SupportSkills->TryEquipAbility(EWAbilitySlot::BasicAttack,
		Shipped.GetBenefits(All).AbilitiesByNode.FindRef(TEXT("Melee.Sweep"))));
	TestTrue(TEXT("Sweep direction request accepted"), SupportSkills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	SupportWorld.Advance(0.9f);
	TestEqual(TEXT("Sweep hits front enemy"), Enemy->FindComponentByClass<UWHealthComponent>()->GetHealth(), 60.0f);
	TestEqual(TEXT("Sweep also hits second enemy in the wider cone"), SideEnemy->FindComponentByClass<UWHealthComponent>()->GetHealth(), 80.0f);
	return true;
}
#endif
