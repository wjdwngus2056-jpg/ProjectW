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
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Status/Development/WStatusTestSupport.h"
#include "ProjectW/AbilitySystem/Variants/WSpellUpgradeDefinition.h"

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
	FWAbilityContext SurfaceAim = Aim;
	SurfaceAim.bHasAimLocation = true;
	SurfaceAim.AimLocation = FVector(200, 0, -200);
	SurfaceAim.AimSurfaceNormal = FVector::UpVector;
	TestTrue(TEXT("Homing without target still fires"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, SurfaceAim).IsAccepted());
	AWBoltProjectile* Miss = LastBolt();
	if (!TestNotNull(TEXT("No-target projectile"), Miss))
		return false;
	const auto* MissMove = Miss->FindComponentByClass<UProjectileMovementComponent>();
	TestFalse(TEXT("No target uses straight movement"), MissMove->bIsHomingProjectile);
	TestTrue(TEXT("No target preserves downward cursor surface aim for fire suppression"),
		MissMove->Velocity.GetSafeNormal().Z < -0.5 && MissMove->Velocity.X > 0);
	ClearBolts();
	World.Advance(Skills->GetCooldownRemaining(BaseId) + 0.02f);
	// 바닥 조준과 몸 회전 지연이 있어도 수평 조준 전방의 가장 가까운 적을 선택해야 한다.
	auto SpawnCandidate = [&](FVector Location, uint8 TeamId = 2)
	{
		auto* Candidate = World.World->SpawnActor<APawn>();
		auto* Body = NewObject<USphereComponent>(Candidate);
		Candidate->AddInstanceComponent(Body);
		Candidate->SetRootComponent(Body);
		Body->InitSphereRadius(25);
		Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Body->RegisterComponent();
		Candidate->SetActorLocation(Location);
		auto* CandidateTeam = NewObject<UWCombatTeamComponent>(Candidate);
		CandidateTeam->TeamId = TeamId;
		CandidateTeam->HostileTeamIds = { 1 };
		Candidate->AddInstanceComponent(CandidateTeam);
		CandidateTeam->RegisterComponent();
		auto* Health = NewObject<UWHealthComponent>(Candidate);
		Candidate->AddInstanceComponent(Health);
		Health->RegisterComponent();
		return Candidate;
	};
	APawn* Target = SpawnCandidate(FVector(420, 480, 100));
	APawn* FarCentered = SpawnCandidate(FVector(900, 0, 100));
	SpawnCandidate(FVector(-90, 0, 100));
	SpawnCandidate(FVector(100, -300, 100));
	SpawnCandidate(FVector(100, 0, 100), 1);
	SpawnCandidate(FVector(1500, 0, 100));
	SpawnCandidate(FVector(230, -92, 100));
	auto* Wall = World.World->SpawnActor<AActor>();
	auto* WallBody = NewObject<USphereComponent>(Wall);
	Wall->AddInstanceComponent(WallBody);
	Wall->SetRootComponent(WallBody);
	WallBody->InitSphereRadius(30);
	WallBody->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	WallBody->RegisterComponent();
	Wall->SetActorLocation(FVector(150, -60, 100));
	Skills->GetOwner()->SetActorRotation(FRotator(0, 180, 0));
	FWAbilityContext HomingAim = Aim;
	HomingAim.bHasAimLocation = true;
	HomingAim.AimLocation = FVector(150, 0, -300);
	HomingAim.AimSurfaceNormal = FVector::UpVector;
	HomingAim.TargetActor = FarCentered;
	TestTrue(TEXT("Homing shot accepts common request"), Skills->TryActivateAbility(BaseId, HomingAim).IsAccepted());
	AWBoltProjectile* Tracked = LastBolt();
	if (!TestNotNull(TEXT("Tracked projectile"), Tracked))
		return false;
	const auto* Move = Tracked->FindComponentByClass<UProjectileMovementComponent>();
	TestTrue(TEXT("Eligible hostile acquires tracking"), Move->bIsHomingProjectile);
	TestEqual(TEXT("Nearest clear forward hostile wins over centered explicit target, ally, rear and covered candidates"),
		Move->HomingTargetComponent.Get(), Target->GetRootComponent());
	TestTrue(TEXT("Tracked shot starts exactly along horizontal mouse forward, not ground or target direction"),
		Move->Velocity.GetSafeNormal().Equals(FVector::ForwardVector, 0.001f));
	FarCentered->SetActorLocation(FVector(130, -200, 100));
	World.Advance(0.12f);
	const float TurnDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
		FVector::DotProduct(Move->Velocity.GetSafeNormal2D(), FVector::ForwardVector), -1.0, 1.0)));
	TestTrue(TEXT("Actual projectile visibly bends at least 15 degrees within 0.12 seconds"), TurnDegrees >= 15 && Tracked->GetActorLocation().Y > 10);
	TestEqual(TEXT("A closer new candidate does not steal the airborne projectile"), Move->HomingTargetComponent.Get(), Target->GetRootComponent());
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

	// 기존 공통 실행 검사 안에서 지연 타격·강제 이동의 수명과 실제 상태/피해만 확인한다.
	const auto* UpgradeTable = GetDefault<UWSpellVariantSettings>()->UpgradeTable.LoadSynchronous();
	UClass* QClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse.AS_PrototypeAreaPulse_C"));
	if (!TestNotNull(TEXT("Saved Q definition"), QClass) || !TestNotNull(TEXT("Saved upgrades"), UpgradeTable))
		return false;
	for (bool bVortex : { false, true })
	{
		FWSkillTestWorld AreaWorld(true);
		auto* AreaSkills = AreaWorld.AddSkills(nullptr, QClass);
		auto* CasterTeam = NewObject<UWCombatTeamComponent>(AreaSkills->GetOwner());
		AreaSkills->GetOwner()->AddInstanceComponent(CasterTeam);
		CasterTeam->RegisterComponent();
		const FName QId(TEXT("PrototypeAreaPulse"));
		auto* QOriginal = AreaSkills->FindAbility(QId);
		const FName VariantId(bVortex ? TEXT("AreaPulse.Vortex") : TEXT("AreaPulse.Barrage"));
		const FName UpgradeId(bVortex ? TEXT("AreaPulse.Vortex.Pressure") : TEXT("AreaPulse.Barrage.Baptism"));
		const auto* Variant = Table->FindRow<FWSpellVariantDefinition>(VariantId, TEXT("QTest"));
		const auto* Upgrade = UpgradeTable->FindRow<FWSpellUpgradeDefinition>(UpgradeId, TEXT("QTest"));
		if (!TestNotNull(TEXT("Q variant row"), Variant) || !TestNotNull(TEXT("Q upgrade row"), Upgrade))
			return false;
		// 실제 보행 바닥을 준비해 흡인이 빈 공간이나 벽을 무시하는지 함께 판정한다.
		auto* Ground = AreaWorld.World->SpawnActor<AActor>();
		auto* FloorMesh = NewObject<UStaticMeshComponent>(Ground);
		Ground->AddInstanceComponent(FloorMesh);
		Ground->SetRootComponent(FloorMesh);
		FloorMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		FloorMesh->SetWorldScale3D(FVector(40, 40, 1));
		FloorMesh->SetCollisionProfileName(TEXT("BlockAll"));
		FloorMesh->RegisterComponent();
		Ground->SetActorLocation(FVector(0, 0, -50));
		auto SpawnEnemy = [&](FVector Position, bool bAlly = false)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			auto* Target = AreaWorld.World->SpawnActor<AWAICharacter>(Position, FRotator::ZeroRotator, Params);
			Target->GetCharacterMovement()->SetComponentTickEnabled(false);
			Target->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Target->FindComponentByClass<UWHealthComponent>()->SetDamageEnabled(true);
			auto* TargetTeam = Target->FindComponentByClass<UWCombatTeamComponent>();
			TargetTeam->TeamId = bAlly ? 1 : 2;
			TargetTeam->HostileTeamIds = { uint8(bAlly ? 2 : 1) };
			return Target;
		};
		auto HealthOf = [](AActor* Actor) { return Actor->FindComponentByClass<UWHealthComponent>()->GetHealth(); };
		auto StatusOf = [](AActor* Actor) { return Actor->FindComponentByClass<UWStatusEffectComponent>(); };
		auto SpeedOf = [&](AActor* Actor) { return StatusOf(Actor)->GetSpeedMultiplier(); };
		FWAbilityContext AreaAim;
		AreaAim.bHasAimLocation = true;
		AreaAim.AimLocation = FVector(450, 0, 0);
		AreaAim.AimSurfaceNormal = FVector::UpVector;
		AreaAim.AimDirection = FVector::ForwardVector;
		TestTrue(TEXT("Base Q still executes once"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
		TestEqual(TEXT("Base Q ends immediately"), QOriginal->GetState(), EWAbilityState::Idle);
		const float QCooldown = AreaSkills->GetCooldownRemaining(QId);
		TestTrue(TEXT("Q action variant accepted"), AreaSkills->ApplyMissionVariant(*Variant, VariantId));
		TestEqual(TEXT("Q selection retains cooldown"), AreaSkills->GetCooldownRemaining(QId), QCooldown);
		TestEqual(TEXT("Q cannot bypass cooldown"), AreaSkills->TryActivateAbility(QId, AreaAim).Status, EWAbilityRequestStatus::Cooldown);
		AreaWorld.Advance(QCooldown + 0.02f);
		auto* Main = SpawnEnemy(bVortex ? FVector(650, 0, 90) : FVector(450, 65, 90));
		auto* Partial = SpawnEnemy(bVortex ? FVector(270, 180, 90) : FVector(520, -50, 90));
		auto* Ally = SpawnEnemy(bVortex ? FVector(450, 220, 90) : FVector(350, 50, 90), true);
		auto* Covered = SpawnEnemy(bVortex ? FVector(450, -210, 90) : FVector(450, -95, 90));
		auto* AreaWall = AreaWorld.World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(AreaWall);
		AreaWall->AddInstanceComponent(Box);
		AreaWall->SetRootComponent(Box);
		Box->SetBoxExtent(FVector(bVortex ? 70 : 40, 8, 100));
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Box->RegisterComponent();
		AreaWall->SetActorLocation(FVector(450, bVortex ? -100 : -45, 100));
		auto* MainPart = StatusOf(Main)->FindPart(TEXT("Body"));
		if (!TestNotNull(TEXT("Target shared status body"), MainPart))
			return false;
		const FVector MainStart = Main->GetActorLocation();
		if (!bVortex)
		{
			auto* Fuel = AreaWorld.World->SpawnActor<AActor>();
			auto* FuelBody = NewObject<USphereComponent>(Fuel);
			Fuel->AddInstanceComponent(FuelBody);
			Fuel->SetRootComponent(FuelBody);
			FuelBody->InitSphereRadius(8);
			FuelBody->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			FuelBody->RegisterComponent();
			Fuel->SetActorLocation(FVector(540, 35, 10));
			auto* Fire = WStatusTest::AddFirePart(Fuel);
			Fire->MaximumIntensity = 500;
			Fire->SpreadSettings.IgnitionProbability = 0;
			Fire->Initialize();
			TestTrue(TEXT("Prepared fire ignites"), Fire->TryIgnite());
			TestTrue(TEXT("Barrage first shared request"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
			TestEqual(TEXT("First barrage hit uses reduced damage"), HealthOf(Main), 86.f);
			AreaWorld.Advance(0.26f);
			TestEqual(TEXT("Exactly two scheduled hits"), HealthOf(Main), 72.f);
			Partial->SetActorLocation(FVector(1200, 1000, 90));
			TestTrue(TEXT("Baptism can be acquired during barrage"), AreaSkills->ApplyMissionUpgrade(UpgradeId, *Upgrade));
			AreaWorld.Advance(0.26f);
			TestEqual(TEXT("Three hits total without component duplicates"), HealthOf(Main), 58.f);
			TestEqual(TEXT("Leaving fixed area avoids third hit"), HealthOf(Partial), 72.f);
			TestTrue(TEXT("Three actual contacts strongly suppress fire"), FMath::IsNearlyEqual(Fire->GetIntensity(), 338.f));
			TestTrue(TEXT("Barrage applies shared wet and slow"), MainPart->IsActive(TEXT("Wet")) && FMath::IsNearlyEqual(SpeedOf(Main), 0.6f));
			AreaWorld.Advance(1.6f);
			TestEqual(TEXT("Mid-cast upgrade leaves old slow duration unchanged"), SpeedOf(Main), 1.f);
			const auto* Wet = StatusOf(Main)->FindDefinition(TEXT("Wet"));
			if (!TestNotNull(TEXT("Existing wet definition"), Wet))
				return false;
			const float WetDuration = Wet->Duration;
			AreaWorld.Advance(WetDuration + 0.1f);
			TestFalse(TEXT("Mid-cast upgrade leaves old wet duration unchanged"), MainPart->IsActive(TEXT("Wet")));
			Main->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(100);
			Partial->SetActorLocation(FVector(520, -50, 90));
			TestTrue(TEXT("Next barrage takes Baptism snapshot"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
			AreaWorld.Advance(0.26f);
			Partial->SetActorLocation(FVector(1200, 1000, 90));
			AreaWorld.Advance(0.26f);
			AreaWorld.Advance(1.6f);
			TestTrue(TEXT("Three-hit completion extends slow only on full-hit enemy"), FMath::IsNearlyEqual(SpeedOf(Main), 0.6f) && SpeedOf(Partial) == 1);
			AreaWorld.Advance(WetDuration - 1.5f);
			TestTrue(TEXT("Baptism extends shared wet duration"), MainPart->IsActive(TEXT("Wet")));
			AreaWorld.Advance(2.f);
			TestFalse(TEXT("Extended wet still expires"), MainPart->IsActive(TEXT("Wet")));
		}
		else
		{
			auto* OuterMove = CastChecked<UWStatusCharacterMovement>(Partial->GetCharacterMovement());
			TestTrue(TEXT("Target action movement has independent owner"), OuterMove->BeginActionMovement(AreaSkills, 999));
			const FVector OuterStart = Partial->GetActorLocation();
			const FVector CoveredStart = Covered->GetActorLocation();
			const FVector AllyStart = Ally->GetActorLocation();
			TestTrue(TEXT("Vortex begins on same request"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
			AreaWorld.Advance(0.3f);
			TestEqual(TEXT("Vortex damage waits until pull finishes"), HealthOf(Main), 100.f);
			TestTrue(TEXT("Vortex actually pulls living hostile towards center"), Main->GetActorLocation().X < MainStart.X - 40);
			TestTrue(TEXT("Pressure can be acquired while pulling"), AreaSkills->ApplyMissionUpgrade(UpgradeId, *Upgrade));
			AreaWorld.Advance(0.32f);
			TestEqual(TEXT("Running vortex keeps pre-upgrade damage"), HealthOf(Main), 47.5f);
			TestTrue(TEXT("Pull preserves other movement owner"), Partial->GetActorLocation().Equals(OuterStart) && OuterMove->OwnsActionMovement(AreaSkills, 999));
			TestTrue(TEXT("Pull excludes ally and covered enemy"), Covered->GetActorLocation().Equals(CoveredStart) && Ally->GetActorLocation().Equals(AllyStart));
			Main->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(100);
			Partial->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(100);
			Main->SetActorLocation(MainStart);
			AreaWorld.Advance(AreaSkills->GetCooldownRemaining(QId) + 0.02f);
			TestTrue(TEXT("Next vortex takes Pressure snapshot"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
			AreaWorld.Advance(0.62f);
			TestTrue(TEXT("Center-only bonus actual damage"), FMath::IsNearlyEqual(HealthOf(Main), 21.25f));
			TestEqual(TEXT("Outer ring keeps normal variant damage"), HealthOf(Partial), 47.5f);
			OuterMove->EndActionMovement(AreaSkills, 999);
			FHitResult SweepHit;
			auto* CoveredMove = CastChecked<UWStatusCharacterMovement>(Covered->GetCharacterMovement());
			CoveredMove->MoveExternal(FVector(0, 250, 0), SweepHit);
			TestTrue(TEXT("External displacement capsule sweep stops at wall"), SweepHit.bBlockingHit && Covered->GetActorLocation().Y < -140);
			const FVector BeforeVoid = Main->GetActorLocation();
			FHitResult VoidHit;
			TestFalse(TEXT("External displacement refuses missing floor"), CastChecked<UWStatusCharacterMovement>(Main->GetCharacterMovement())->MoveExternal(FVector(5000, 0, 0), VoidHit));
			TestTrue(TEXT("Missing floor leaves target in place"), Main->GetActorLocation().Equals(BeforeVoid));
		}
		TestEqual(TEXT("Allies take no Q damage"), HealthOf(Ally), 100.f);
		if (!bVortex)
			TestEqual(TEXT("Wall blocks all barrage hits"), HealthOf(Covered), 100.f);
		else
			TestEqual(TEXT("Wall blocks vortex impact"), HealthOf(Covered), 100.f);
		AreaWorld.Advance(AreaSkills->GetCooldownRemaining(QId) + 0.02f);
		Main->FindComponentByClass<UWHealthComponent>()->TryRestoreHealth(100);
		Main->SetActorLocation(MainStart);
		TestTrue(TEXT("Cancellation scenario starts"), AreaSkills->TryActivateAbility(QId, AreaAim).IsAccepted());
		if (bVortex)
			AreaWorld.Advance(0.2f);
		AreaSkills->ClearMissionVariants();
		const FVector StoppedAt = Main->GetActorLocation();
		const float StoppedHealth = HealthOf(Main);
		AreaWorld.Advance(0.8f);
		TestTrue(TEXT("Cleanup removes all pending pull and hits"), Main->GetActorLocation().Equals(StoppedAt) && HealthOf(Main) == StoppedHealth);
		TestEqual(TEXT("Q cleanup restores base instance"), AreaSkills->FindAbility(QId), QOriginal);
		TestNull(TEXT("Q cleanup removes upgrade"), AreaSkills->FindMissionUpgrade(QId));
	}
	return true;
}
#endif
