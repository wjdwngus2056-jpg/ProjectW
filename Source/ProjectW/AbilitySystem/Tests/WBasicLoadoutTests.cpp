// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WSkillTestWorld.h"

// UI 조작으로 놓치기 쉬운 저장 이행·역할 보존·써클 제외·출동 잠금만 한 검사로 묶는다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWBasicLoadoutTest, "ProjectW.Loadout.BasicContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWBasicLoadoutTest::RunTest(const FString& Parameters)
{
	FWCircleLoadoutRules Rules;
	FString Error;
	if (!TestTrue(TEXT("Shipped independent definitions valid"), Rules.InitializeBasics(
		LoadObject<UDataTable>(nullptr, TEXT("/Game/Items/Data/DT_Circles.DT_Circles")),
		LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Progression/DT_Hotbar.DT_Hotbar")),
		LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Progression/DT_BasicSkills.DT_BasicSkills")), Error)))
		return false;
	TestEqual(TEXT("Six current basics"), Rules.GetBasicSkills().Num(), 6);
	TestEqual(TEXT("Four circles"), Rules.GetCircles().Num(), 4);
	TestFalse(TEXT("Standalone channel is not a basic"), Rules.GetBasicSkills().Contains(TEXT("Fire.WaterBlast")));
	for (const auto& Entry : Rules.GetBasicSkills())
		TestTrue(TEXT("Special attack has no current candidate"), Entry.Value.HotbarSlotId != TEXT("Hotbar.2"));

	FWProgressionState State;
	State.LoadoutVersion = 1;
	State.Currency = 275;
	State.CircleNodes.Add(TEXT("Circle.1"), TEXT("Fire.WaterBlast"));
	State.CircleNodes.Add(TEXT("Circle.2"), TEXT("Fire.WaterPulse"));
	State.HotbarNodes.Add(TEXT("Hotbar.2"), TEXT("Fire.WaterBlast"));
	const FGuid Receipt = FGuid::NewGuid();
	State.RewardReceipts.Add(Receipt, FWProgressionRewardReceipt());
	TestTrue(TEXT("Legacy configuration migrates"), Rules.MigrateBasics(State));
	TestTrue(TEXT("Migrated configuration validates"), Rules.ValidateBasics(State, Error));
	TestTrue(TEXT("Currency and reward receipts preserved"), State.Currency == 275 && State.RewardReceipts.Contains(Receipt));
	TestTrue(TEXT("Legacy channel replaced with basic and Q role corrected"),
		State.CircleNodes.FindRef(TEXT("Circle.1")) == TEXT("Fire.BasicBolt") &&
		State.CircleNodes.FindRef(TEXT("Circle.2")) == TEXT("Fire.WaterPulse") &&
		State.HotbarNodes.FindRef(TEXT("Hotbar.3")) == TEXT("Fire.WaterPulse") && !State.HotbarNodes.Contains(TEXT("Hotbar.2")));
	TestFalse(TEXT("Migration only runs once"), Rules.MigrateBasics(State));
	TestEqual(TEXT("Select melee basic into empty fourth circle"),
		Rules.PlaceBasic(State, TEXT("Melee.Strike"), TEXT("Circle.4.Skill")), EWProgressionResult::Accepted);
	TestEqual(TEXT("Select Q replacement into occupied circle and swap"),
		Rules.PlaceBasic(State, TEXT("Melee.Sweep"), TEXT("Circle.4.Skill")), EWProgressionResult::Accepted);
	TestTrue(TEXT("Input roles survive circle swap"),
		State.CircleNodes.FindRef(TEXT("Circle.2")) == TEXT("Melee.Strike") &&
		State.CircleNodes.FindRef(TEXT("Circle.4")) == TEXT("Melee.Sweep") &&
		State.HotbarNodes.FindRef(TEXT("Hotbar.1")) == TEXT("Melee.Strike") &&
		State.HotbarNodes.FindRef(TEXT("Hotbar.3")) == TEXT("Melee.Sweep"));
	TestEqual(TEXT("Scout cannot enter a circle"), Rules.PlaceBasic(State, TEXT("Strategy.Scout"), TEXT("Circle.1.Skill")), EWProgressionResult::WrongSlot);
	TestEqual(TEXT("Single scout candidate uses common selection"), Rules.PlaceBasic(State, TEXT("Strategy.Scout"), TEXT("Hotbar.5")), EWProgressionResult::Accepted);

	FWSkillTestWorld World;
	auto* Skills = World.AddSkills(nullptr);
	TMap<FName, TSubclassOf<UWAbility>> Classes;
	TMap<FName, TSubclassOf<UWAbility>> Utilities;
	for (const auto& Entry : State.CircleNodes)
		Classes.Add(Entry.Key, Rules.GetBasicSkills()[Entry.Value].AbilityClass.LoadSynchronous());
	Utilities.Add(TEXT("Hotbar.5"), Rules.GetBasicSkills()[TEXT("Strategy.Scout")].AbilityClass.LoadSynchronous());
	TestTrue(TEXT("Shared runtime accepts selected basics"), Skills->ApplyCircleLoadout(Classes, Utilities));
	const FName ScoutAbilityId = Utilities[TEXT("Hotbar.5")].GetDefaultObject()->GetAbilityId();
	TestTrue(TEXT("Scout executes outside circle rune targeting"), Skills->FindAbility(ScoutAbilityId) && Skills->FindCircleForAbility(ScoutAbilityId).IsNone());
	Skills->LockLoadout();
	TestTrue(TEXT("Unchanged progression refresh remains allowed"), Skills->ApplyCircleLoadout(Classes, Utilities));
	Classes.Remove(TEXT("Circle.4"));
	TestFalse(TEXT("Mission lock rejects configuration changes"), Skills->ApplyCircleLoadout(Classes, Utilities));
	return true;
}
#endif
