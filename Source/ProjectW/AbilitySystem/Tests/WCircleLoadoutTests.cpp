// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_FirstAid.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Melee.h"
#include "ProjectW/Systems/Progression/WProgressionSaveStore.h"
#include "WSkillTestWorld.h"

// 저장 이행과 입력/서클 분리의 불변식만 한 검사에 묶는다. 실제 드래그 조작은 사용자가 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWCircleLoadoutTest, "ProjectW.SkillTree.CircleLoadout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWCircleLoadoutTest::RunTest(const FString& Parameters)
{
	auto* Nodes = NewObject<UDataTable>();
	Nodes->RowStruct = FWSkillTreeNode::StaticStruct();
	auto* Aid = NewObject<UWLearnAbilityEffect>();
	Aid->AbilityClass = UWAbility_FirstAid::StaticClass();
	auto* Melee = NewObject<UWLearnAbilityEffect>();
	Melee->AbilityClass = UWAbility_Melee::StaticClass();
	FWSkillTreeNode A;
	A.NodeId = TEXT("Aid");
	A.Effect = Aid;
	Nodes->AddRow(A.NodeId, A);
	A.NodeId = TEXT("Melee");
	A.Effect = Melee;
	Nodes->AddRow(A.NodeId, A);
	FWSkillTreeRules Tree;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("Node definitions"), Tree.Initialize(Nodes, Errors)))
		return false;
	auto* Circles = NewObject<UDataTable>();
	Circles->RowStruct = FWCircleDefinition::StaticStruct();
	FWCircleDefinition Circle;
	Circle.bInitiallyUnlocked = true;
	Circle.SkillSlotId = TEXT("C1.Skill");
	Circle.InitialNodeId = TEXT("Melee");
	Circles->AddRow(TEXT("C1"), Circle);
	Circle.SkillSlotId = TEXT("C2.Skill");
	Circle.InitialNodeId = TEXT("Aid");
	Circle.DisplayOrder = 1;
	Circles->AddRow(TEXT("C2"), Circle);
	auto* Hotbar = NewObject<UDataTable>();
	Hotbar->RowStruct = FWHotbarDefinition::StaticStruct();
	FWHotbarDefinition Bar;
	Bar.DefaultKey = EKeys::LeftMouseButton;
	Hotbar->AddRow(TEXT("Bar1"), Bar);
	Bar.DefaultKey = EKeys::Q;
	Bar.DisplayOrder = 1;
	Hotbar->AddRow(TEXT("Bar2"), Bar);
	FWCircleLoadoutRules Rules;
	FString Error;
	if (!TestTrue(TEXT("Loadout definitions"), Rules.Initialize(Circles, Hotbar, Tree, Error)))
		return false;
	FWProgressionState State;
	State.Currency = 123;
	State.LearnedNodes.Add(TEXT("Aid"));
	State.EquippedNodes.Add(EWAbilitySlot::SpecialAttack, TEXT("Aid"));
	TestTrue(TEXT("Migrate legacy once"), Rules.Migrate(State, Tree));
	TestFalse(TEXT("Migration idempotent"), Rules.Migrate(State, Tree));
	TestTrue(TEXT("Migration preserves balance and learned selection"), State.Currency == 123 && State.CircleNodes.FindRef(TEXT("C2")) == TEXT("Aid"));
	TestTrue(TEXT("Migrated state valid"), Rules.Validate(State, Tree, Error));
	const auto PreviousBars = State.HotbarNodes;
	FWLearnedSkillDrag Drag;
	Drag.OwnerId = FGuid::NewGuid();
	Drag.Revision = 7;
	Drag.NodeId = TEXT("Melee");
	TestEqual(TEXT("Any active can move to upper circle"), Rules.Place(State, Tree, Drag, Drag.OwnerId, 7, TEXT("C2.Skill"), false), EWProgressionResult::Accepted);
	TestTrue(TEXT("Occupied circle swaps without duplication"), State.CircleNodes.FindRef(TEXT("C2")) == TEXT("Melee") && State.CircleNodes.FindRef(TEXT("C1")) == TEXT("Aid"));
	TestTrue(TEXT("Circle movement preserves hotbar references"), State.HotbarNodes.OrderIndependentCompareEqual(PreviousBars));
	const FString SaveSlot = TEXT("CircleLoadoutTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	TestTrue(TEXT("Save schema 2 aggregate"), FWProgressionSaveStore::Save(SaveSlot, State, 1, Error));
	FWProgressionState Restored;
	int64 Revision = 0;
	TestTrue(TEXT("Reload schema 2 aggregate"), FWProgressionSaveStore::Load(SaveSlot, Restored, Revision, Error));
	TestTrue(TEXT("Circle and hotbar survive together"), Revision == 1 && Restored.LoadoutVersion == 1 &&
		Restored.CircleNodes.OrderIndependentCompareEqual(State.CircleNodes) && Restored.HotbarNodes.OrderIndependentCompareEqual(State.HotbarNodes));
	UGameplayStatics::DeleteGameInSlot(SaveSlot + TEXT("_0"), 0);
	UGameplayStatics::DeleteGameInSlot(SaveSlot + TEXT("_1"), 0);
	TestEqual(TEXT("Hotbar can independently swap"), Rules.Place(State, Tree, Drag, Drag.OwnerId, 7, TEXT("Bar2"), true), EWProgressionResult::Accepted);
	TestEqual(TEXT("Stale request rejects"), Rules.Place(State, Tree, Drag, Drag.OwnerId, 8, TEXT("C1.Skill"), false), EWProgressionResult::StaleRequest);
	TestEqual(TEXT("Other owner rejects"), Rules.Place(State, Tree, Drag, FGuid::NewGuid(), 7, TEXT("C1.Skill"), false), EWProgressionResult::StaleRequest);
	State.CircleNodes.Remove(TEXT("C2"));
	TestTrue(TEXT("Unequipped hotbar reference remains valid"), Rules.Validate(State, Tree, Error));
	TestEqual(TEXT("Unequipped skill cannot be assigned to hotbar"), Rules.Place(State, Tree, Drag, Drag.OwnerId, 7, TEXT("Bar1"), true), EWProgressionResult::WrongSlot);
	State.CircleNodes.Add(TEXT("C2"), TEXT("Melee"));
	State.CircleNodes.Add(TEXT("C1"), TEXT("Melee"));
	TestFalse(TEXT("Duplicate circle ability rejected"), Rules.Validate(State, Tree, Error));
	Circle.SkillSlotId = TEXT("C1.Skill");
	Circles->AddRow(TEXT("C2"), Circle);
	TestFalse(TEXT("Duplicate target IDs diagnosed"), Rules.Initialize(Circles, Hotbar, Tree, Error));

	// 실제 실행 도중 서클을 옮겨도 실행 ID·인스턴스·쿨다운이 새로 생기지 않는다.
	FWSkillTestWorld Combat;
	auto* Skills = Combat.AddSkills(UWAbility_Melee::StaticClass());
	TMap<FName, TSubclassOf<UWAbility>> Classes;
	Classes.Add(TEXT("C1"), UWAbility_Melee::StaticClass());
	Classes.Add(TEXT("C2"), UWAbility_FirstAid::StaticClass());
	TestTrue(TEXT("Runtime circle composition"), Skills->ApplyCircleLoadout(Classes));
	auto* Original = Skills->FindAbility(TEXT("PrototypeMelee"));
	FWAbilityContext Aim;
	Aim.AimDirection = FVector::ForwardVector;
	const auto Request = Skills->TryActivateAbility(TEXT("PrototypeMelee"), Aim);
	TestTrue(TEXT("Hotbar ability ID executes real melee"), Request.IsAccepted());
	Classes[TEXT("C1")] = UWAbility_FirstAid::StaticClass();
	Classes[TEXT("C2")] = UWAbility_Melee::StaticClass();
	TestTrue(TEXT("Move during preparation"), Skills->ApplyCircleLoadout(Classes));
	TestTrue(TEXT("Moved instance preserved"), Skills->FindAbility(TEXT("PrototypeMelee")) == Original);
	TestEqual(TEXT("Actual reinforcement circle follows move"), Skills->FindCircleForAbility(TEXT("PrototypeMelee")), FName(TEXT("C2")));
	Combat.Advance(0.9f);
	const float Cooldown = Skills->GetCooldownRemaining(TEXT("PrototypeMelee"));
	TestTrue(TEXT("Moved swing commits cooldown"), Cooldown > 0);
	TestEqual(TEXT("Same ability cannot evade cooldown"), Skills->TryActivateAbility(TEXT("PrototypeMelee"), Aim).Status, EWAbilityRequestStatus::Cooldown);
	Classes.Remove(TEXT("C2"));
	TestTrue(TEXT("Unequip removes executable instance"), Skills->ApplyCircleLoadout(Classes));
	TestEqual(TEXT("Removed skill cannot execute"), Skills->TryActivateAbility(TEXT("PrototypeMelee"), Aim).Status, EWAbilityRequestStatus::EmptySlot);

	// 실제 물 볼트/강화석 정의로 같은 서클 조건이 이동을 따라가는지 확인한다. 가짜 효과를 만들지 않는다.
	TSubclassOf<UWAbility> Bolt = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
	if (!TestNotNull(TEXT("Existing water bolt definition"), Bolt.Get()))
		return false;
	auto* Inventory = NewObject<UWInventoryComponent>(Skills->GetOwner());
	Skills->GetOwner()->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	// 개발 지급 목록의 개수에 의존하지 않고 이 검사의 두 실제 개체를 명시적으로 지급한다.
	Inventory->BeginMission(FGuid::NewGuid(), false);
	TestTrue(TEXT("First explicit test rune"), Inventory->TryGrantItem(TEXT("Rune.WaterPressure")));
	TestTrue(TEXT("Second explicit test rune"), Inventory->TryGrantItem(TEXT("Rune.WaterPressure")));
	auto MoveRune = [&](FName Source, FName Target)
	{
		const auto View = Inventory->GetSnapshot();
		const auto* Slot = View.Slots.FindByPredicate([Source](const auto& S) { return S.SlotId == Source; });
		if (!Slot)
			return false;
		auto Move = Slot->Drag;
		Move.TargetSlotId = Target;
		FText Reason;
		return Inventory->TryMoveItem(Move, Reason);
	};
	Classes.Empty();
	Classes.Add(TEXT("Circle.1"), Bolt);
	TestTrue(TEXT("Water bolt in first circle"), Skills->ApplyCircleLoadout(Classes));
	TestTrue(TEXT("Actual mission rune equips"), MoveRune(TEXT("Bag.01"), TEXT("Circle.1.Socket.1")));
	const UWAbility* Definition = Bolt.GetDefaultObject();
	const auto* Features = FindFProperty<FStructProperty>(UWAbility::StaticClass(), TEXT("SupportedModifierFeatures"))
		->ContainerPtrToValuePtr<FGameplayTagContainer>(Definition);
	auto Bonus = [&]() { return Inventory->GetSuppressionBonus(Definition->GetAbilityId(), Definition->GetAbilityTags(), *Features); };
	TestEqual(TEXT("Same circle rune contributes"), Bonus(), 25.0f);
	Classes.Empty();
	Classes.Add(TEXT("Circle.2"), Bolt);
	TestTrue(TEXT("Existing early skill moves to upper circle"), Skills->ApplyCircleLoadout(Classes));
	TestEqual(TEXT("Old circle rune no longer contributes"), Bonus(), 0.0f);
	TestTrue(TEXT("Rune moves to new circle"), MoveRune(TEXT("Circle.1.Socket.1"), TEXT("Circle.2.Socket.1")));
	TestTrue(TEXT("Additional socket accepts second rune"), MoveRune(TEXT("Bag.02"), TEXT("Circle.2.Socket.2")));
	TestEqual(TEXT("Actual destination runes stack"), Bonus(), 50.0f);
	return true;
}
#endif
