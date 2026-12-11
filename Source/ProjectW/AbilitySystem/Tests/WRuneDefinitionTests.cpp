// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/Items/Data/WItemCatalog.h"
#include "ProjectW/Actors/Status/Development/WStatusTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "ProjectW/UI/Inventory/WInventoryWidget.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"
#include "ProjectW/UI/Inventory/WRuneLinkWidget.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Bolt.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_WaterBlast.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_FirstAid.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "WSkillTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWRuneDefinitionTest, "ProjectW.Runes.DefinitionsAndExecution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWRuneDefinitionTest::RunTest(const FString& Parameters)
{
	// 저장 에셋과 같은 카탈로그를 검사한다. 사용자 진행 저장이나 콘텐츠를 수정하지 않는다.
	FWItemCatalog Catalog;
	FString Error;
	UWItemSettings* Settings = GetMutableDefault<UWItemSettings>();
	if (!TestTrue(TEXT("Shipped catalog loads"), Catalog.Load(*Settings, Error)))
	{
		AddError(Error);
		return false;
	}
	TestNotNull(TEXT("Legacy stable rune ID resolves"), Catalog.Find(TEXT("Rune.WaterPressure")));
	TestNotNull(TEXT("Generic weapon ID resolves"), Catalog.Find(TEXT("Development.WeaponContract")));
	const auto* Jet = Catalog.Find(TEXT("Rune.WaterJet"));
	if (!TestNotNull(TEXT("Beam rune from rare table"), Jet))
		return false;
	TestEqual(TEXT("Rarity comes from table registration"), Jet->Rarity, EWRuneRarity::Rare);
	{
		// 중복 정의를 조용히 덮어쓰지 않는지 실제 DataTable 복사본으로 확인한다.
		auto* Duplicate = DuplicateObject<UDataTable>(Settings->RareRuneTable.LoadSynchronous(), GetTransientPackage());
		const auto* Common = Settings->CommonRuneTable.LoadSynchronous();
		Duplicate->AddRow(TEXT("Rune.WaterPressure"), *Common->FindRow<FWRuneDefinition>(TEXT("Rune.WaterPressure"), TEXT("Test")));
		TGuardValue<TSoftObjectPtr<UDataTable>> Override(Settings->RareRuneTable, Duplicate);
		TestFalse(TEXT("Cross-table duplicate rejected atomically"), Catalog.Load(*Settings, Error));
		TestTrue(TEXT("Duplicate diagnosis includes stable ID"), Error.Contains(TEXT("Rune.WaterPressure")));
		TestEqual(TEXT("Failed catalog publishes no partial rows"), Catalog.Num(), 0);
	}
	TestTrue(TEXT("Original settings restored"), Catalog.Load(*Settings, Error));
	TestEqual(TEXT("Add and ratio composition"), WAbilityStats::Resolve(EWAbilityStat::Healing, 20,
		{ { EWAbilityStat::Healing, EWStatOperation::Ratio, 0.5f }, { EWAbilityStat::Healing, EWStatOperation::Add, 10 } }), 45.0f);
	// 표시용으로 쿼리를 펼쳐도 Any/None의 의미와 공용 한글 태그 이름이 보존돼야 한다.
	FGameplayTagQueryExpression Any, None, Both;
	Any.AnyTagsMatch().AddTag(TEXT("Skill.Element.Water")).AddTag(TEXT("Skill.Element.Fire"));
	None.NoTagsMatch().AddTag(TEXT("Skill.Type.Melee"));
	Both.AllExprMatch().AddExpr(Any).AddExpr(None);
	const FString Condition = WEnhancementPresentation::Query(FGameplayTagQuery::BuildQuery(Both)).ToString();
	TestTrue(TEXT("Query display preserves nested any and none"), Condition.Contains(TEXT("하나 이상")) && Condition.Contains(TEXT("제외")) &&
		Condition.Contains(TEXT("[물]")) && Condition.Contains(TEXT("[불]")) && Condition.Contains(TEXT("[근접]")));

	FWSkillTestWorld Scene;
	UClass* BoltClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
	if (!TestNotNull(TEXT("Existing water bolt BP"), BoltClass))
		return false;
	auto* Skills = Scene.AddSkills(BoltClass, UWAbility_WaterBlast::StaticClass());
	TMap<FName, TSubclassOf<UWAbility>> Loadout;
	Loadout.Add(TEXT("Circle.1"), BoltClass);
	Loadout.Add(TEXT("Circle.2"), UWAbility_WaterBlast::StaticClass());
	TestTrue(TEXT("Real circle loadout"), Skills->ApplyCircleLoadout(Loadout));
	auto* Inventory = NewObject<UWInventoryComponent>(Skills->GetOwner());
	Skills->GetOwner()->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	const FGuid Attempt = FGuid::NewGuid();
	Inventory->BeginMission(Attempt, true);
	auto CountItems = [&]() { return Inventory->GetSnapshot().Slots.FilterByPredicate([](const auto& S) { return S.Drag.ItemId.IsValid(); }).Num(); };
	TestEqual(TEXT("Existing development mission grant supplies two definitions"), CountItems(), 2);
	Inventory->BeginMission(Attempt, true);
	TestEqual(TEXT("Repeated mission start grants once"), CountItems(), 2);
	// 실제 저장된 항목 클래스를 생성해 이름·등급·아이콘 바인딩과 빈 칸 정리를 확인한다.
	auto* Controller = Scene.World->SpawnActor<APlayerController>();
	Controller->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	UClass* ItemClass = LoadClass<UWItemSlotWidget>(nullptr, TEXT("/Game/UI/Inventory/WBP_ItemSlot.WBP_ItemSlot_C"));
	auto* ItemWidget = ItemClass ? CreateWidget<UWItemSlotWidget>(Controller, ItemClass) : nullptr;
	if (!TestNotNull(TEXT("Saved Designer item creates"), ItemWidget))
		return false;
	const auto ItemView = Inventory->GetSnapshot();
	const auto* Filled = ItemView.Slots.FindByPredicate([](const auto& S) { return S.SlotId == TEXT("Bag.01"); });
	ItemWidget->ApplySnapshot(*Filled);
	const auto* ItemName = Cast<UTextBlock>(ItemWidget->GetWidgetFromName(TEXT("ItemName")));
	const auto* Rarity = Cast<UTextBlock>(ItemWidget->GetWidgetFromName(TEXT("RarityLabel")));
	const auto* Icon = Cast<UImage>(ItemWidget->GetWidgetFromName(TEXT("ItemIcon")));
	TestTrue(TEXT("Runtime Designer receives name rarity and texture"), ItemName && ItemName->GetText().EqualTo(Filled->ItemName) &&
		Rarity && Rarity->GetText().EqualTo(Filled->RarityText) && Icon && Icon->GetBrush().GetResourceObject() == Filled->Icon.Get());
	const auto* TargetTags = Cast<UTextBlock>(ItemWidget->GetWidgetFromName(TEXT("TagLabel")));
	const auto* EffectStatus = Cast<UTextBlock>(ItemWidget->GetWidgetFromName(TEXT("EffectStateLabel")));
	TestTrue(TEXT("Stored rune shows real requirements and stored state"), TargetTags && TargetTags->GetText().ToString().Contains(TEXT("[투사체]")) &&
		EffectStatus && Filled->EffectState == EWRuneEffectState::Stored && EffectStatus->GetText().EqualTo(WEnhancementPresentation::State(Filled->EffectState)));
	UClass* LinkClass = LoadClass<UWRuneLinkWidget>(nullptr, TEXT("/Game/UI/Inventory/WBP_RuneLink.WBP_RuneLink_C"));
	auto* Link = LinkClass ? CreateWidget<UWRuneLinkWidget>(Controller, LinkClass) : nullptr;
	if (!TestNotNull(TEXT("Stored Designer glow creates"), Link))
		return false;
	Link->ApplyState(true);
	const auto* Glow = Link->GetWidgetFromName(TEXT("ActiveGlow"));
	TestTrue(TEXT("Accepted state illuminates glow"), Link->IsActive() && Glow && Glow->GetVisibility() == ESlateVisibility::HitTestInvisible);
	Link->ApplyState(false);
	TestTrue(TEXT("Rejected state clears glow"), !Link->IsActive() && Glow && Glow->GetVisibility() == ESlateVisibility::Collapsed);
	ItemWidget->ApplySnapshot(FWItemSlotView());
	TestTrue(TEXT("Empty snapshot clears previous icon"), Icon && !Icon->GetBrush().GetResourceObject());
	auto Move = [&](FName Source, FName Target)
	{
		const auto View = Inventory->GetSnapshot();
		const auto* Slot = View.Slots.FindByPredicate([Source](const auto& S) { return S.SlotId == Source; });
		if (!Slot)
			return false;
		auto Request = Slot->Drag;
		Request.TargetSlotId = Target;
		FText Reason;
		return Inventory->TryMoveItem(Request, Reason);
	};
	TestTrue(TEXT("Bolt rune equips through existing move API"), Move(TEXT("Bag.01"), TEXT("Circle.1.Socket.1")));
	TestTrue(TEXT("Beam rune in same circle for tag mismatch check"), Move(TEXT("Bag.02"), TEXT("Circle.1.Socket.2")));
	auto CheckSlotState = [&](FName SlotId, EWRuneEffectState Expected)
	{
		const auto View = Inventory->GetSnapshot();
		const auto* Slot = View.Slots.FindByPredicate([SlotId](const auto& S) { return S.SlotId == SlotId; });
		TestTrue(TEXT("Snapshot state uses the execution evaluator"), Slot && Slot->EffectState == Expected);
		if (Slot)
			TestEqual(TEXT("Only active links publish a target ability"), !Slot->LinkedAbilityId.IsNone(), Expected == EWRuneEffectState::Active);
	};
	CheckSlotState(TEXT("Circle.1.Socket.1"), EWRuneEffectState::Active);
	CheckSlotState(TEXT("Circle.1.Socket.2"), EWRuneEffectState::TagMismatch);
	TestEqual(TEXT("Other circle is explicitly diagnosed"), Inventory->GetRuneEffectState(Filled->Drag.ItemId, TEXT("WaterBlast")), EWRuneEffectState::OtherCircle);
	const UWAbility* Bolt = Skills->FindAbility(TEXT("Test_Bolt"));
	const UWAbility* Beam = Skills->FindAbility(TEXT("WaterBlast"));
	auto Read = [&](const UWAbility* Ability, FName Id, const TArray<EWAbilityStat>& Supported)
	{
		return Inventory->GetStatModifiers(Id, Ability->GetAbilityTags(), Supported, FGameplayTagContainer());
	};
	if (!Bolt || !Beam)
		return false;
	TestEqual(TEXT("Same-circle wrong beam tag does not mix into bolt"),
		WAbilityStats::Resolve(EWAbilityStat::Suppression, 25, Read(Bolt, TEXT("Test_Bolt"), Bolt->GetSupportedStats())), 50.0f);
	TestTrue(TEXT("Unsupported stat rejects entire rune"), Read(Bolt, TEXT("Test_Bolt"), { EWAbilityStat::CooldownSeconds }).IsEmpty());
	TestTrue(TEXT("Other circle beam receives no modifiers"), Read(Beam, TEXT("WaterBlast"), Beam->GetSupportedStats()).IsEmpty());
	TestTrue(TEXT("Beam rune moves to its actual circle"), Move(TEXT("Circle.1.Socket.2"), TEXT("Circle.2.Socket.1")));
	CheckSlotState(TEXT("Circle.2.Socket.1"), EWRuneEffectState::Active);
	TestEqual(TEXT("Beam ratio uses per-second base"),
		WAbilityStats::Resolve(EWAbilityStat::Suppression, 60, Read(Beam, TEXT("WaterBlast"), Beam->GetSupportedStats())), 90.0f);

	AActor* Target = Scene.World->SpawnActor<AActor>();
	auto* Surface = NewObject<USphereComponent>(Target);
	Target->AddInstanceComponent(Surface);
	Target->SetRootComponent(Surface);
	Surface->InitSphereRadius(35);
	Surface->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Surface->RegisterComponent();
	Target->SetActorLocation(FVector(500, 0, 100));
	auto* Fire = WStatusTest::AddFirePart(Target);

	Fire->MaximumIntensity = 1000;
	Fire->bStartsBurning = true;
	Fire->Initialize();
	FWAbilityContext Aim;
	Aim.AimDirection = FVector::ForwardVector;
	Aim.bHasAimLocation = true;
	Aim.AimLocation = Target->GetActorLocation();
	const float BeforeBolt = Fire->GetIntensity();
	TestTrue(TEXT("Real water bolt launches"), Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim).IsAccepted());
	TestTrue(TEXT("Remove rune after launch"), Move(TEXT("Circle.1.Socket.1"), TEXT("Bag.01")));
	Scene.Advance(0.6f);
	TestEqual(TEXT("Flying bolt keeps 50 suppression snapshot"), BeforeBolt - Fire->GetIntensity(), 50.0f);
	// 준비 중 변경도 다음 실행에만 반영한다. 사용자 에셋 대신 이번 인스턴스만 조정한다.
	FindFProperty<FFloatProperty>(Bolt->GetClass(), TEXT("WindupSeconds"))->SetPropertyValue_InContainer(const_cast<UWAbility*>(Bolt), 0.2f);
	TestTrue(TEXT("Rune re-equips for preparation snapshot"), Move(TEXT("Bag.01"), TEXT("Circle.1.Socket.1")));
	const float BeforePrepared = Fire->GetIntensity();
	TestTrue(TEXT("Prepared bolt starts"), Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim).IsAccepted());
	TestTrue(TEXT("Rune removed before commit"), Move(TEXT("Circle.1.Socket.1"), TEXT("Bag.01")));
	// 준비 0.2초 + 표면까지 약 0.45초의 실제 비행을 모두 기다린다.
	Scene.Advance(0.8f);
	TestEqual(TEXT("Preparing bolt retains activation value"), BeforePrepared - Fire->GetIntensity(), 50.0f);

	const float BeforeBeam = Fire->GetIntensity();
	const auto Channel = Skills->TryActivateAbility(TEXT("WaterBlast"), Aim);
	TestTrue(TEXT("Real beam starts"), Channel.IsAccepted());
	TestTrue(TEXT("Remove rune during channel"), Move(TEXT("Circle.2.Socket.1"), TEXT("Bag.02")));
	Scene.Advance(0.4f);
	Skills->ReleaseAbility(TEXT("WaterBlast"), Channel.ExecutionId);
	TestTrue(TEXT("Running channel retains 90 per-second snapshot"), FMath::IsNearlyEqual(BeforeBeam - Fire->GetIntensity(), 36.0f, 1.0f));

	// 새 스탯도 선언만 하지 않고 실제 회복 수신점과 커밋 쿨다운에 연결한다.
	Loadout[TEXT("Circle.2")] = UWAbility_FirstAid::StaticClass();
	TestTrue(TEXT("Healing ability uses existing circle path"), Skills->ApplyCircleLoadout(Loadout));
	// 태그가 같아도 진압 수신점이 없는 술법은 연결을 켜지 않는다. 이번 임시 인스턴스만 조정한다.
	auto* HealingAbility = Skills->FindAbility(TEXT("PrototypeFirstAid"));
	FindFProperty<FStructProperty>(HealingAbility->GetClass(), TEXT("AbilityTags"))
		->ContainerPtrToValuePtr<FGameplayTagContainer>(HealingAbility)->AppendTags(Beam->GetAbilityTags());
	TestTrue(TEXT("Matching-tag unsupported rune equips"), Move(TEXT("Bag.02"), TEXT("Circle.2.Socket.1")));
	CheckSlotState(TEXT("Circle.2.Socket.1"), EWRuneEffectState::UnsupportedStat);
	TestTrue(TEXT("Unsupported rune returns to storage"), Move(TEXT("Circle.2.Socket.1"), TEXT("Bag.02")));
	auto* Health = NewObject<UWHealthComponent>(Skills->GetOwner());
	Skills->GetOwner()->AddInstanceComponent(Health);
	Health->RegisterComponent();
	Health->SetMaxHealth(200);
	TestTrue(TEXT("Legendary definition grants without code branch"), Inventory->TryGrantItem(TEXT("Rune.FirstAidMastery")));
	TestTrue(TEXT("Legendary definition equips"), Move(TEXT("Bag.03"), TEXT("Circle.2.Socket.1")));
	const float BeforeHealing = Health->GetHealth();
	TestTrue(TEXT("Real modified healing executes"), Skills->TryActivateAbility(TEXT("PrototypeFirstAid"), Aim).IsAccepted());
	TestEqual(TEXT("Healing ratio reaches health component"), Health->GetHealth() - BeforeHealing, 37.5f);
	TestEqual(TEXT("Cooldown ratio reaches common commit"), Skills->GetCooldownRemaining(TEXT("PrototypeFirstAid")), 6.0f);

	// 일반 아이템은 같은 슬롯 판정과 Owner 수명을 유지한다.
	TestTrue(TEXT("Generic owner item grants"), Inventory->TryGrantItem(TEXT("Development.WeaponContract")));
	TestFalse(TEXT("Generic weapon rejected by rune socket"), Move(TEXT("Bag.03"), TEXT("Circle.1.Socket.1")));
	TestTrue(TEXT("Generic weapon equips compatible slot"), Move(TEXT("Bag.03"), TEXT("Equipment.Weapon")));
	Inventory->EndMission();
	TestEqual(TEXT("Mission cleanup keeps only owner item"), CountItems(), 1);
	TestTrue(TEXT("No next-execution mission modifiers remain"), Read(Beam, TEXT("WaterBlast"), Beam->GetSupportedStats()).IsEmpty());
	TestFalse(TEXT("Mission rune cannot grant outside an attempt"), Inventory->TryGrantItem(TEXT("Rune.WaterPressure")));
	Inventory->BeginMission(FGuid::NewGuid(), true);
	TestEqual(TEXT("New attempt grants fresh items"), CountItems(), 3);
	return true;
}
#endif
