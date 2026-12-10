// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Components/SphereComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_WaterBlast.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "WSkillTestWorld.h"

/** 요청한 실행 계약만 한 빈 월드에서 검사한다. 실제 미션의 물리 키/난이도 검증과 구분한다. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWMissionVariantContractTest, "ProjectW.Skills.MissionVariants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWMissionVariantContractTest::RunTest(const FString& Parameters)
{
	const auto* Table = GetDefault<UWSpellVariantSettings>()->DefinitionTable.LoadSynchronous();
	UClass* BaseClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
	if (!TestNotNull(TEXT("Saved variant definitions"), Table) || !TestNotNull(TEXT("Saved base ability"), BaseClass))
		return false;
	const auto* Homing = Table->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Homing"), TEXT("Test"));
	const auto* Channel = Table->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Channel"), TEXT("Test"));
	if (!TestNotNull(TEXT("Homing row"), Homing) || !TestNotNull(TEXT("Channel row"), Channel))
		return false;
	FWSkillTestWorld World;
	auto* Skills = World.AddSkills(BaseClass);
	const FName BaseId = BaseClass->GetDefaultObject<UWAbility>()->GetAbilityId();
	auto* Original = Skills->FindAbility(BaseId);
	auto* Team = NewObject<UWCombatTeamComponent>(Skills->GetOwner());
	Skills->GetOwner()->AddInstanceComponent(Team);
	Team->RegisterComponent();
	auto LastBolt = [&]() -> AWBoltProjectile*
	{
		for (TActorIterator<AWBoltProjectile> It(World.World); It; ++It)
			return *It;
		return nullptr;
	};
	auto ClearBolts = [&]()
	{
		for (TActorIterator<AWBoltProjectile> It(World.World); It; ++It)
			It->Destroy();
	};
	FWAbilityContext Aim;
	Aim.AimDirection = FVector::ForwardVector;
	TestTrue(TEXT("Base fires"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, Aim).IsAccepted());
	AWBoltProjectile* Existing = LastBolt();
	if (!TestNotNull(TEXT("Base projectile"), Existing))
		return false;
	const auto* ExistingMove = Existing->FindComponentByClass<UProjectileMovementComponent>();
	TestFalse(TEXT("Base homing defaults false"), ExistingMove->bIsHomingProjectile);
	const float BeforeSelection = Skills->GetCooldownRemaining(BaseId);
	TestTrue(TEXT("Homing selected during cooldown"), Skills->ApplyMissionVariant(*Homing));
	TestEqual(TEXT("Selection preserves exact remaining cooldown"), Skills->GetCooldownRemaining(BaseId), BeforeSelection);
	TestEqual(TEXT("Same-slot next request cannot bypass cooldown"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, Aim).Status, EWAbilityRequestStatus::Cooldown);
	TestFalse(TEXT("Already fired base projectile stays straight"), ExistingMove->bIsHomingProjectile);
	TestFalse(TEXT("Second variant cannot stack"), Skills->ApplyMissionVariant(*Channel));
	TestEqual(TEXT("Slot query resolves effective instance"), Skills->GetEquippedAbility(EWAbilitySlot::BasicAttack), Skills->FindAbility(BaseId));
	TestEqual(TEXT("Base identity stays unchanged"), Original->GetAbilityId(), BaseId);
	ClearBolts();
	World.Advance(BeforeSelection + 0.02f);
	TestTrue(TEXT("Homing without target still fires"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, Aim).IsAccepted());
	AWBoltProjectile* Miss = LastBolt();
	if (!TestNotNull(TEXT("No-target projectile"), Miss))
		return false;
	const auto* MissMove = Miss->FindComponentByClass<UProjectileMovementComponent>();
	TestFalse(TEXT("No target uses straight movement"), MissMove->bIsHomingProjectile);
	TestTrue(TEXT("Original aim remains forward"), MissMove->Velocity.GetSafeNormal().Equals(FVector::ForwardVector, 0.001f));
	ClearBolts();
	World.Advance(Skills->GetCooldownRemaining(BaseId) + 0.02f);
	APawn* Target = World.World->SpawnActor<APawn>();
	auto* Body = NewObject<USphereComponent>(Target);
	Target->AddInstanceComponent(Body);
	Target->SetRootComponent(Body);
	Body->InitSphereRadius(30);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->RegisterComponent();
	Target->SetActorLocation(FVector(650, 200, 100));
	auto* EnemyTeam = NewObject<UWCombatTeamComponent>(Target);
	EnemyTeam->TeamId = 2;
	EnemyTeam->HostileTeamIds = { 1 };
	Target->AddInstanceComponent(EnemyTeam);
	EnemyTeam->RegisterComponent();
	auto* Health = NewObject<UWHealthComponent>(Target);
	Target->AddInstanceComponent(Health);
	Health->RegisterComponent();
	TestTrue(TEXT("Homing shot accepts common request"), Skills->TryActivateAbility(BaseId, Aim).IsAccepted());
	AWBoltProjectile* Tracked = LastBolt();
	if (!TestNotNull(TEXT("Tracked projectile"), Tracked))
		return false;
	const auto* Move = Tracked->FindComponentByClass<UProjectileMovementComponent>();
	TestTrue(TEXT("Eligible hostile acquires tracking"), Move->bIsHomingProjectile);
	TestEqual(TEXT("Homing points at target scene component"), Move->HomingTargetComponent.Get(), Target->GetRootComponent());
	World.Advance(0.08f);
	TestTrue(TEXT("Projectile actually turns toward target"), Move->Velocity.Y > 0);
	const float Acceleration = Move->HomingAccelerationMagnitude;
	Skills->ClearMissionVariants();
	TestEqual(TEXT("Existing homing projectile retains snapshot"), Move->HomingAccelerationMagnitude, Acceleration);
	TestTrue(TEXT("Existing homing projectile retains tracking"), Move->bIsHomingProjectile);
	TestEqual(TEXT("Reset restores base instance"), Skills->FindAbility(BaseId), Original);
	ClearBolts();
	TestTrue(TEXT("Channel replacement can be selected"), Skills->ApplyMissionVariant(*Channel));
	const auto* Effective = Skills->FindAbility(BaseId);
	TestTrue(TEXT("Actual implementation is WaterBlast"), Effective->IsA<UWAbility_WaterBlast>());
	TestEqual(TEXT("Replacement keeps base ID"), Effective->GetAbilityId(), BaseId);
	TestTrue(TEXT("Beam tag is effective"), Effective->GetAbilityTags().HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("Skill.Type.Beam"))));
	TestFalse(TEXT("Projectile tag is absent"), Effective->GetAbilityTags().HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("Skill.Type.Projectile"))));
	TestEqual(TEXT("Channel selection also preserves pending base cooldown"), Skills->TryActivateAbility(BaseId, Aim).Status, EWAbilityRequestStatus::Cooldown);
	World.Advance(Skills->GetCooldownRemaining(BaseId) + 0.02f);
	FWAbilityContext HeldAim = Aim;
	HeldAim.AimSource = FWReadAbilityAim::CreateLambda([](FWAbilityAim& Out)
	{
		Out.AimDirection = FVector::ForwardVector;
		return true;
	});
	const auto Held = Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, HeldAim);
	TestTrue(TEXT("Same slot begins channel"), Held.IsAccepted());
	World.Advance(0.1f);
	TestEqual(TEXT("Held input keeps channel alive"), Effective->GetState(), EWAbilityState::Committed);
	Skills->ReleaseSlot(EWAbilitySlot::BasicAttack, Held.ExecutionId);
	TestEqual(TEXT("Release ends actual channel"), Effective->GetState(), EWAbilityState::Idle);
	TestTrue(TEXT("Replacement cooldown recorded under base ID"), Skills->GetCooldownRemaining(BaseId) > 2.5f);
	Skills->ClearMissionVariants();
	TestEqual(TEXT("Mission reset restores base"), Skills->FindAbility(BaseId), Original);
	return true;
}
#endif
