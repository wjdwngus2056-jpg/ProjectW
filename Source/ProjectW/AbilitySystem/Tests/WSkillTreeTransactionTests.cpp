// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Progression/WSkillTreeRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_FirstAid.h"
#include "ProjectW/Systems/Progression/WProgressionSaveStore.h"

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
	FWSkillTreeRules Rules;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("Valid complete graph"), Rules.Initialize(Table, Errors)))
		return false;
	FWProgressionState State;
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
	TestEqual(TEXT("Learned active can equip"), Rules.Equip(State, Aid.NodeId), EWProgressionResult::Accepted);
	TestEqual(TEXT("Passive cannot equip"), Rules.Equip(State, Boost.NodeId), EWProgressionResult::UnknownNode);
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
	return true;
}
#endif
