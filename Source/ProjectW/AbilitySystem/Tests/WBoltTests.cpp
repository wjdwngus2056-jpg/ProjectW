// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "ProjectW/AbilitySystem/Skill/WAbility_Bolt.h"
#include "ProjectW/Actors/Status/Development/WStatusTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "BrainComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "WAbilityTestTypes.h"
#include "WSkillTestWorld.h"

namespace
{
	int32 CountBolts(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AWBoltProjectile> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWBoltProjectileTest, "ProjectW.Skills.BoltProjectile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWBoltProjectileTest::RunTest(const FString& Parameters)
{
	FWSkillTestWorld TestWorld;
	UWSkillComponent* Skills = TestWorld.AddSkills(UWAbility_Bolt::StaticClass());
	UWAbility* Ability = Skills->GetEquippedAbility(EWAbilitySlot::BasicAttack);
	AWAbilityDamageTestTarget* Target = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(
		FVector(250.0, 0.0, 100.0), FRotator::ZeroRotator);
	int32 EndCount = 0;
	const FDelegateHandle EndHandle = Skills->OnAbilityEnded.AddLambda([this, &EndCount](FName, uint64, bool bCancelled)
	{
		++EndCount;
		TestFalse(TEXT("Bolt ends normally"), bCancelled);
	});
	const auto Shot = Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector);
	TestTrue(TEXT("Bolt request accepted"), Shot.IsAccepted());
	TestEqual(TEXT("Exactly one projectile"), CountBolts(TestWorld.World), 1);
	TestEqual(TEXT("Ability ends immediately after launch"), Ability->GetState(), EWAbilityState::Idle);
	TestEqual(TEXT("One normal end notification"), EndCount, 1);
	TestEqual(TEXT("Rapid repeat rejected"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).Status, EWAbilityRequestStatus::Cooldown);
	TestWorld.Advance(0.1f);
	TestEqual(TEXT("Projectile ignores caster collision"), CountBolts(TestWorld.World), 1);
	TestWorld.Advance(0.3f);
	TestEqual(TEXT("Blocking impact destroys projectile"), CountBolts(TestWorld.World), 0);
	TestEqual(TEXT("Impact damage occurs once"), Target->HitCount, 1);
	TestEqual(TEXT("Configured damage applied"), Target->TotalDamage, 10.0f);
	UPrimitiveComponent* TargetCollision = CastChecked<UPrimitiveComponent>(Target->GetRootComponent());
	TargetCollision->SetCollisionObjectType(ECC_Pawn);
	TestTrue(TEXT("Shot against Pawn accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	TestWorld.Advance(0.4f);
	TestEqual(TEXT("Enemy Pawn collision retained"), Target->HitCount, 2);
	TargetCollision->SetCollisionObjectType(ECC_WorldStatic);
	TestTrue(TEXT("Shot against world geometry accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).IsAccepted());
	TestWorld.Advance(0.4f);
	TestEqual(TEXT("WorldStatic collision retained"), Target->HitCount, 3);

	TestTrue(TEXT("Second shot after cooldown"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::RightVector).IsAccepted());
	TestWorld.Advance(2.2f);
	TestEqual(TEXT("Miss expires by lifespan"), CountBolts(TestWorld.World), 0);
	TestEqual(TEXT("Miss does not damage target"), Target->HitCount, 3);
	Target->Destroy();

	AWAbilityDamageTestTarget* NearFloor = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(
		FVector(250, 0, 0), FRotator::ZeroRotator);
	CastChecked<UBoxComponent>(NearFloor->GetRootComponent())->SetBoxExtent(FVector(238, 40, 4));
	AWAbilityDamageTestTarget* AimedTile = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(
		FVector(500, 0, 0), FRotator::ZeroRotator);
	CastChecked<UBoxComponent>(AimedTile->GetRootComponent())->SetBoxExtent(FVector(12, 40, 4));

	// 얕은 입사각에서도 앞 바닥 대신 커서가 가리킨 타일에 충돌해야 한다.
	FWAbilityContext SurfaceAim;
	SurfaceAim.AimDirection = FVector::ForwardVector;
	SurfaceAim.bHasAimLocation = true;
	SurfaceAim.AimLocation = FVector(500, 0, 4);
	SurfaceAim.AimSurfaceNormal = FVector::UpVector;
	TestTrue(TEXT("Floor shot accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, SurfaceAim).IsAccepted());
	TestWorld.Advance(0.6f);
	TestEqual(TEXT("Floor shot hits aimed tile"), AimedTile->HitCount, 1);
	TestEqual(TEXT("Floor shot clears the adjacent tile"), NearFloor->HitCount, 0);
	TestEqual(TEXT("Floor hit stops projectile"), CountBolts(TestWorld.World), 0);

	AWAbilityDamageTestTarget* LowObject = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(
		FVector(300, 100, 23), FRotator::ZeroRotator);
	CastChecked<UBoxComponent>(LowObject->GetRootComponent())->SetBoxExtent(FVector(6));
	FWAbilityContext LowAim = SurfaceAim;
	LowAim.AimLocation = FVector(300, 100, 29);
	TestTrue(TEXT("Low object shot accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, LowAim).IsAccepted());
	TestWorld.Advance(0.4f);
	TestEqual(TEXT("Bolt can hit a small low object"), LowObject->HitCount, 1);

	AWAbilityDamageTestTarget* Wall = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(
		FVector(160, 0, 70), FRotator::ZeroRotator);
	TestTrue(TEXT("Blocked shot accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, SurfaceAim).IsAccepted());
	TestWorld.Advance(0.6f);
	TestEqual(TEXT("First obstacle intercepts the aimed bolt"), Wall->HitCount, 1);
	TestEqual(TEXT("Blocked shot cannot damage its aim point"), AimedTile->HitCount, 1);

	FWSkillTestWorld::SetClass(Ability, TEXT("ProjectileClass"), nullptr);
	TestEqual(TEXT("Invalid projectile class rejected before commit"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, FVector::ForwardVector).Status, EWAbilityRequestStatus::CustomConditionFailed);
	TestEqual(TEXT("Invalid projectile config has no cooldown"), Skills->GetCooldownRemaining(Ability->GetAbilityId()), 0.0f);
	TestEqual(TEXT("Invalid projectile config spawns nothing"), CountBolts(TestWorld.World), 0);
	Skills->OnAbilityEnded.Remove(EndHandle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWBoltPlayerCollisionTest, "ProjectW.Skills.BoltDoesNotPushPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWBoltPlayerCollisionTest::RunTest(const FString& Parameters)
{
	FWSkillTestWorld TestWorld(/*bUseGameMode=*/true);
	if (!TestNotNull(TEXT("Pawn damage test has an authority GameMode"), TestWorld.World->GetAuthGameMode()))
	{
		return false;
	}

	const FTransform Transform(FVector(0.0, 0.0, 100.0));
	AWPlayerCharacter* Character = TestWorld.World->SpawnActorDeferred<AWPlayerCharacter>(
		AWPlayerCharacter::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	UWSkillComponent* Skills = Character->FindComponentByClass<UWSkillComponent>();
	FWSkillTestWorld::SetClass(Skills, TEXT("BasicAbilityClass"), UWAbility_Bolt::StaticClass());
	Character->FinishSpawning(Transform);
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Flying);
	const FVector Directions[] = { FVector::ForwardVector, FVector::RightVector, -FVector::ForwardVector, -FVector::RightVector };
	for (const FVector& Direction : Directions)
	{
		const FVector Before = Character->GetActorLocation();
		TestTrue(TEXT("Shot accepted"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack, Direction).IsAccepted());
		const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BoltPlayerOverlap), false, Character);
		TestFalse(TEXT("Spawned Bolt must not be a blocking overlap for the player capsule"),
			TestWorld.World->OverlapBlockingTestByChannel(Capsule->GetComponentLocation(), Capsule->GetComponentQuat(),
				Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), QueryParams,
				FCollisionResponseParams(Capsule->GetCollisionResponseToChannels())));
		// 발사 직후 작은 이동 스윕에서도 투사체와 겹침 보정이 일어나면 안 됩니다.
		Character->AddMovementInput(-Direction);
		TestWorld.Advance(1.0f / 60.0f);
		const double Distance = FVector::Dist2D(Before, Character->GetActorLocation());
		TestTrue(FString::Printf(TEXT("Shot must not depenetrate player (distance=%.3f)"), Distance), Distance < 2.0);
		Movement->StopMovementImmediately();
		TestWorld.Advance(0.3f);
	}

	// 커서 없이 대상만 고른 적도 같은 볼트로 플레이어를 맞힐 수 있다.
	UWSkillComponent* EnemySkills = TestWorld.AddSkills(UWAbility_Bolt::StaticClass());
	AActor* Enemy = EnemySkills->GetOwner();
	Enemy->SetActorLocation(FVector(380, 0, 300));
	auto* EnemyTeam = NewObject<UWCombatTeamComponent>(Enemy);
	Enemy->AddInstanceComponent(EnemyTeam);
	EnemyTeam->TeamId = 2;
	EnemyTeam->HostileTeamIds = { 1 };
	EnemyTeam->RegisterComponent();

	const auto* Health = Character->FindComponentByClass<UWHealthComponent>();
	const float HealthBefore = Health->GetHealth();
	const FVector PositionBefore = Character->GetActorLocation();
	FWAbilityContext EnemyAim;
	EnemyAim.AimDirection = -FVector::ForwardVector;
	EnemyAim.TargetActor = Character;
	TestTrue(TEXT("AI shot accepted without a cursor"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).IsAccepted());
	TestWorld.Advance(0.6f);
	TestEqual(TEXT("Hostile bolt reaches the player at a different height"), Health->GetHealth(), HealthBefore - 10.0f);
	TestTrue(TEXT("Hostile bolt impact does not move the player"), Character->GetActorLocation().Equals(PositionBefore));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWSharedFireBoltTest, "ProjectW.Skills.SharedFireBolt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWSharedFireBoltTest::RunTest(const FString& Parameters)
{
	UClass* FireClass = LoadClass<UWAbility_Bolt>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_FireBolt.AS_FireBolt_C"));
	auto* RangedProfile = LoadObject<UWAIAgentProfile>(nullptr, TEXT("/Game/AI/Prototype/DA_FirstMissionRanged.DA_FirstMissionRanged"));
	auto* FollowerProfile = LoadObject<UWAIAgentProfile>(nullptr, TEXT("/Game/AI/Prototype/DA_PrototypeFollower.DA_PrototypeFollower"));
	if (!TestNotNull(TEXT("Fire Bolt definition"), FireClass) || !TestNotNull(TEXT("Ranged profile"), RangedProfile) ||
		!TestNotNull(TEXT("Follower profile"), FollowerProfile))
	{
		return false;
	}

	FWSkillTestWorld TestWorld(true);
	TestWorld.World->CreateAISystem();
	// 저장된 화염 BP도 새 네이티브 피격 캡슐을 상속하고 이동 응답을 되돌리지 않아야 한다.
	UClass* FlameClass = LoadClass<AWAICharacter>(nullptr,
		TEXT("/Game/Actors/AI/Prototype/BP_PrototypeFlameThreat.BP_PrototypeFlameThreat_C"));
	if (!TestNotNull(TEXT("Saved flame enemy blueprint"), FlameClass))
	{
		return false;
	}
	auto* Flame = TestWorld.World->SpawnActor<AWAICharacter>(FlameClass, FVector(2500, 2000, 100), FRotator::ZeroRotator);
	TestEqual(TEXT("Saved flame movement capsule ignores skill projectiles"),
		Flame->GetCapsuleComponent()->GetCollisionResponseToChannel(WCollisionChannels::SkillProjectile), ECR_Ignore);
	TestEqual(TEXT("Saved flame visual mesh has no collision"),
		Flame->FindComponentByClass<UStaticMeshComponent>()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	UCapsuleComponent* FlameHitCapsule = nullptr;
	TInlineComponentArray<UCapsuleComponent*> FlameCapsules(Flame);
	for (UCapsuleComponent* Capsule : FlameCapsules)
	{
		if (Capsule->GetFName() == TEXT("ProjectileHitCapsule"))
		{
			FlameHitCapsule = Capsule;
		}
	}
	if (!TestNotNull(TEXT("Saved flame inherits the separate hit capsule"), FlameHitCapsule))
	{
		return false;
	}
	TestEqual(TEXT("Flame hit capsule blocks skill projectiles"),
		FlameHitCapsule->GetCollisionResponseToChannel(WCollisionChannels::SkillProjectile), ECR_Block);
	TestEqual(TEXT("Flame hit capsule cannot block pawn movement"),
		FlameHitCapsule->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);
	Flame->Destroy();

	auto* Player = TestWorld.World->SpawnActor<AWPlayerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	auto* PlayerSkills = Player->FindComponentByClass<UWSkillComponent>();
	TestTrue(TEXT("Player can equip identical Fire Bolt without an unlock rule"), PlayerSkills->TryEquipAbility(EWAbilitySlot::BasicAttack, FireClass));

	auto SpawnAgent = [&](UWAIAgentProfile* Profile, FVector Position)
	{
		const FTransform Transform(FRotator(0, 180, 0), Position);
		auto* Agent = TestWorld.World->SpawnActorDeferred<AWAICharacter>(AWAICharacter::StaticClass(), Transform);
		Agent->Profile = Profile;
		FWSkillTestWorld::SetClass(Agent->FindComponentByClass<UWSkillComponent>(), TEXT("BasicAbilityClass"), FireClass);
		Agent->FinishSpawning(Transform);
		Agent->GetCharacterMovement()->DisableMovement();
		// 인지 후보 주입 후 요청 한 번을 관찰한다. 반복 BT 실행으로 결과가 섞이지 않게 한다.
		if (auto* AI = Cast<AWAIController>(Agent->GetController()))
		{
			AI->GetBrainComponent()->StopLogic(TEXT("Single request observation"));
		}
		return Agent;
	};
	auto* Enemy = SpawnAgent(RangedProfile, FVector(600, 0, 100));
	auto* EnemySkills = Enemy->FindComponentByClass<UWSkillComponent>();
	auto* Controller = Cast<AWAIController>(Enemy->GetController());
	if (!TestNotNull(TEXT("Enemy uses common controller"), Controller))
	{
		return false;
	}
	auto* Ally = SpawnAgent(RangedProfile, FVector(300, 0, 100));
	const auto* PlayerHealth = Player->FindComponentByClass<UWHealthComponent>();
	const auto* AllyHealth = Ally->FindComponentByClass<UWHealthComponent>();
	const float InitialHealth = PlayerHealth->GetHealth();
	const FVector InitialPosition = Player->GetActorLocation();
	FWAbilityContext EnemyAim;
	EnemyAim.AimDirection = -FVector::ForwardVector;
	EnemyAim.TargetActor = Player;
	Controller->GetAIPerceptionComponent()->RegisterStimulus(Player,
		FAIStimulus(*GetDefault<UAISense_Sight>(), 1.0f, InitialPosition, Enemy->GetActorLocation()));
	Controller->GetAIPerceptionComponent()->ProcessStimuli();
	TestTrue(TEXT("AI selects Fire Bolt from its range hint"), Controller->TryExecuteAction(EWAIAction::EngageHostile));
	TestEqual(TEXT("Fire Bolt prepares before launch"), EnemySkills->GetEquippedAbility(EWAbilitySlot::BasicAttack)->GetState(), EWAbilityState::Preparing);
	TestEqual(TEXT("Windup creates no damaging projectile"), CountBolts(TestWorld.World), 0);
	TestWorld.Advance(0.68f);
	TestEqual(TEXT("Windup launches exactly one bolt"), CountBolts(TestWorld.World), 1);
	// 발사 직후 탄이 몸 안에 있을 때 몬스터의 이동 질의도 자기 탄을 무시해야 한다.
	const UCapsuleComponent* EnemyCapsule = Enemy->GetCapsuleComponent();
	TestFalse(TEXT("AI movement capsule has no blocking overlap with its own freshly launched bolt"),
		TestWorld.World->OverlapBlockingTestByChannel(EnemyCapsule->GetComponentLocation(), EnemyCapsule->GetComponentQuat(),
			EnemyCapsule->GetCollisionObjectType(), EnemyCapsule->GetCollisionShape(),
			FCollisionQueryParams(SCENE_QUERY_STAT(FireBoltCasterOverlap), false, Enemy),
			FCollisionResponseParams(EnemyCapsule->GetCollisionResponseToChannels())));
	Player->SetActorLocation(FVector(0, 220, 100));
	TestWorld.Advance(2.0f);
	TestEqual(TEXT("A visible flying bolt can be dodged sideways"), PlayerHealth->GetHealth(), InitialHealth);
	TestEqual(TEXT("Miss expires at the configured travel limit"), CountBolts(TestWorld.World), 0);

	Player->SetActorLocation(InitialPosition);
	TestTrue(TEXT("Enemy retries after cooldown"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).IsAccepted());
	TestWorld.Advance(2.7f);
	TestEqual(TEXT("Enemy bolt damages separate player hit capsule once"), PlayerHealth->GetHealth(), InitialHealth - 12.0f);
	TestTrue(TEXT("Impact preserves player position"), Player->GetActorLocation().Equals(InitialPosition));
	TestEqual(TEXT("Same-team pawn is ignored by path and projectile"), AllyHealth->GetHealth(), 100.0f);
	Ally->Destroy();

	// 엄폐는 시작 시 거부하고, 예고 중 새로 생긴 엄폐도 커밋 시 거부한다.
	auto* Wall = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(FVector(300, 0, 100), FRotator::ZeroRotator);
	TestEqual(TEXT("Covered target is rejected"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).Status, EWAbilityRequestStatus::CustomConditionFailed);
	Wall->SetActorLocation(FVector(300, 300, 100));
	TestTrue(TEXT("Clear target starts windup"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).IsAccepted());
	Wall->SetActorLocation(FVector(300, 0, 100));
	TestWorld.Advance(0.8f);
	TestEqual(TEXT("Cover appearing during windup prevents launch"), CountBolts(TestWorld.World), 0);
	TestEqual(TEXT("Failed commit consumes no cooldown"), EnemySkills->GetCooldownRemaining(TEXT("FireBolt")), 0.0f);
	Wall->SetActorLocation(FVector(300, 300, 100));
	TestTrue(TEXT("Shot before cover appears"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).IsAccepted());
	TestWorld.Advance(0.72f);
	Wall->SetActorLocation(FVector(300, 0, 100));
	TestWorld.Advance(2.0f);
	TestEqual(TEXT("Flight hits first cover once"), Wall->HitCount, 1);
	TestEqual(TEXT("Cover prevents player damage"), PlayerHealth->GetHealth(), InitialHealth - 12.0f);
	Wall->Destroy();
	Player->SetActorLocation(FVector(-800, 0, 100));
	TestEqual(TEXT("Out of range request rejected"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).Status, EWAbilityRequestStatus::CustomConditionFailed);
	Player->SetActorLocation(InitialPosition);
	TestTrue(TEXT("Cancelable windup starts"), EnemySkills->TryActivateSlot(EWAbilitySlot::BasicAttack, EnemyAim).IsAccepted());
	EnemySkills->SetSkillsEnabled(false);
	TestWorld.Advance(0.8f);
	TestEqual(TEXT("Disable clears pending launch"), CountBolts(TestWorld.World), 0);
	Enemy->SetActorLocation(FVector(600, 400, 100));

	// 동료 NPC도 같은 정의와 Controller를 사용해 적대 팀을 맞힌다.
	auto* Follower = SpawnAgent(FollowerProfile, InitialPosition);
	Player->SetActorLocation(FVector(-250, 400, 100));
	auto* FollowerAI = Cast<AWAIController>(Follower->GetController());
	if (!TestNotNull(TEXT("Follower uses common controller"), FollowerAI))
	{
		return false;
	}
	Enemy->SetAgentEnabled(true);
	CastChecked<AWAIController>(Enemy->GetController())->GetBrainComponent()->StopLogic(TEXT("Target only"));
	FollowerAI->GetAIPerceptionComponent()->RegisterStimulus(Enemy,
		FAIStimulus(*GetDefault<UAISense_Sight>(), 1.0f, Enemy->GetActorLocation(), Follower->GetActorLocation()));
	FollowerAI->GetAIPerceptionComponent()->ProcessStimuli();
	TestTrue(TEXT("Follower selects same Fire Bolt"), FollowerAI->TryExecuteAction(EWAIAction::EngageHostile));
	TestWorld.Advance(2.0f);
	const auto* EnemyHealth = Enemy->FindComponentByClass<UWHealthComponent>();
	TestEqual(TEXT("Follower bolt damages hostile team"), EnemyHealth->GetHealth(), 88.0f);
	Follower->Destroy();

	FWAbilityContext CursorAim;
	CursorAim.AimDirection = FVector::ForwardVector;
	CursorAim.bHasAimLocation = true;
	CursorAim.AimLocation = Enemy->GetActorLocation();
	TestTrue(TEXT("Player surface context runs identical definition"), PlayerSkills->TryActivateSlot(EWAbilitySlot::BasicAttack, CursorAim).IsAccepted());
	TestWorld.Advance(2.0f);
	TestEqual(TEXT("Player Fire Bolt uses same damage path"), EnemyHealth->GetHealth(), 76.0f);

	// 실제 충돌의 Fire 태그·확률 스냅샷을 확인한다. 지속 확산은 켜지 않고 시전자 기본 확률만 고정한다.
	auto* Emitter = NewObject<UWFireEmitterComponent>(Player);
	Player->AddInstanceComponent(Emitter);
	Emitter->SpreadSettings.IgnitionProbability = 1.0f;
	Emitter->RegisterComponent();
	auto* Fuel = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(FVector(150, 400, 100), FRotator::ZeroRotator);
	auto* Fire = WStatusTest::AddFirePart(Fuel);

	Fire->Initialize();
	CursorAim.AimLocation = Fuel->GetActorLocation();
	TestWorld.Advance(PlayerSkills->GetCooldownRemaining(TEXT("FireBolt")) + 0.1f);
	TestTrue(TEXT("Fire Bolt can target a flammable surface"), PlayerSkills->TryActivateSlot(EWAbilitySlot::BasicAttack, CursorAim).IsAccepted());
	TestWorld.Advance(0.72f);
	Emitter->SpreadSettings.IgnitionProbability = 0.0f;
	TestWorld.Advance(1.0f);
	TestFalse(TEXT("Launched Fire Bolt retains its ignition snapshot"), Fire->IsExtinguished());
	TestEqual(TEXT("Environment receives one physical impact"), Fuel->HitCount, 1);
	TestEqual(TEXT("Shared definition CDO remains idle"), FireClass->GetDefaultObject<UWAbility>()->GetState(), EWAbilityState::Idle);
	return true;
}
#endif
