// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/AbilitySystem/Skill/WAbility_GroundAttack.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "WSkillTestWorld.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Bolt.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Fire/WTemporaryFireTile.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "BrainComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"

namespace
{
	void SetFloat(UObject* Object, FName Name, float Value)
	{
		FindFProperty<FFloatProperty>(Object->GetClass(), Name)->SetPropertyValue_InContainer(Object, Value);
	}

	void SetInt(UObject* Object, FName Name, int32 Value)
	{
		FindFProperty<FIntProperty>(Object->GetClass(), Name)->SetPropertyValue_InContainer(Object, Value);
	}

	void AddTeam(AActor* Actor, uint8 Id)
	{
		auto* Team = NewObject<UWCombatTeamComponent>(Actor);
		Actor->AddInstanceComponent(Team);
		Team->TeamId = Id;
		Team->HostileTeamIds = { static_cast<uint8>(Id == 1 ? 2 : 1) };
		Team->RegisterComponent();
	}

	AActor* MakeTarget(UWorld* World, FVector Location)
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* Body = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Body);
		Actor->SetRootComponent(Body);
		Body->SetBoxExtent(FVector(15));
		Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Body->RegisterComponent();
		Actor->SetActorLocation(Location);
		AddTeam(Actor, 1);
		auto* Health = NewObject<UWHealthComponent>(Actor);
		Actor->AddInstanceComponent(Health);
		Health->MaxHealth = 1000;
		Health->RegisterComponent();
		return Actor;
	}

	int32 CountTiles(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AWTemporaryFireTile> It(World); It; ++It)
			++Count;
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFirstBossEncounterTest, "ProjectW.Skills.FirstBossEncounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWFirstBossEncounterTest::RunTest(const FString& Parameters)
{
	// 실제 충돌/체력/타이머를 사용하는 좁은 전투 경계 검사다. 콘텐츠 맵을 자동 플레이하지 않는다.
	FWSkillTestWorld Scene(true);
	UWSkillComponent* Skills = Scene.AddSkills(nullptr);
	AddTeam(Skills->GetOwner(), 2);
	TestTrue(TEXT("Three abilities share the ID activation path"), Skills->ApplyCircleLoadout({
		{ TEXT("Explosion"), UWAbility_RadialExplosion::StaticClass() },
		{ TEXT("Burst"), UWAbility_Bolt::StaticClass() },
		{ TEXT("Stomp"), UWAbility_FireStomp::StaticClass() } }));
	FWAbilityContext Request;
	Request.AimDirection = FVector::ForwardVector;
	AActor* Inside = MakeTarget(Scene.World, FVector(590, 0, 100));
	AActor* Outside = MakeTarget(Scene.World, FVector(605, 60, 100));
	const auto* InsideHealth = Inside->FindComponentByClass<UWHealthComponent>();
	const auto* OutsideHealth = Outside->FindComponentByClass<UWHealthComponent>();
	UWAbility* Explosion = Skills->FindAbility(TEXT("FirstBoss.Explosion"));
	SetFloat(Explosion, TEXT("BaseCooldownSeconds"), 0);
	TestTrue(TEXT("Explosion begins"), Skills->TryActivateAbility(Explosion->GetAbilityId(), Request).IsAccepted());
	auto Previews = Skills->GetActiveAttackTelegraphs();
	if (!TestEqual(TEXT("One circular preview"), Previews.Num(), 1))
		return false;
	TestEqual(TEXT("Preview radius matches configured damage radius"), Previews[0].Footprint.Extent.X, 600.0);
	TestTrue(TEXT("Inside center belongs to the preview"), Previews[0].Footprint.ContainsActorCenter(Inside->GetActorLocation()));
	TestFalse(TEXT("Intersecting capsule outside the circle is excluded"), Previews[0].Footprint.ContainsActorCenter(Outside->GetActorLocation()));
	Scene.Advance(0.9f);
	TestEqual(TEXT("No early damage"), InsideHealth->GetHealth(), 1000.0f);
	// 시전자 이동 이후에도 처음 게시한 범위를 사용한다.
	Skills->GetOwner()->SetActorLocation(FVector(-100, 0, 100));
	Scene.Advance(0.15f);
	TestEqual(TEXT("Inside takes one explosion"), InsideHealth->GetHealth(), 980.0f);
	TestEqual(TEXT("Outside takes no explosion"), OutsideHealth->GetHealth(), 1000.0f);
	TestTrue(TEXT("Normal end removes preview"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	TestTrue(TEXT("Cancelable explosion begins"), Skills->TryActivateAbility(Explosion->GetAbilityId(), Request).IsAccepted());
	Skills->CancelAllAbilities();
	Scene.Advance(1.1f);
	TestEqual(TEXT("Cancelled preparation never damages"), InsideHealth->GetHealth(), 980.0f);
	TestTrue(TEXT("Cancelled preview removed"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	Skills->GetOwner()->SetActorLocation(FVector(0, 0, 100));
	Inside->SetActorLocation(FVector(300, 0, 100));
	Outside->SetActorLocation(FVector(3000, 1000, 100));

	UWAbility* Burst = Skills->FindAbility(TEXT("Bolt"));
	SetFloat(Burst, TEXT("BaseCooldownSeconds"), 0);
	SetFloat(Burst, TEXT("WindupSeconds"), 0.2f);
	SetFloat(Burst, TEXT("BurstInterval"), 0.2f);
	SetFloat(Burst, TEXT("MaxRange"), 1000);
	SetInt(Burst, TEXT("MinBurstCount"), 5);
	SetInt(Burst, TEXT("MaxBurstCount"), 5);
	int32 Shots = 0;
	const auto SpawnHandle = Scene.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&Shots](AActor* Actor)
	{
		if (Actor->IsA<AWBoltProjectile>())
			++Shots;
	}));
	TestTrue(TEXT("Five shot burst accepted"), Skills->TryActivateAbility(TEXT("Bolt"), Request).IsAccepted());
	Previews = Skills->GetActiveAttackTelegraphs();
	TestEqual(TEXT("Burst advertises shot count"), Previews[0].RepeatCount, 5);
	TestEqual(TEXT("No projectile during windup"), Shots, 0);
	Scene.Advance(0.25f);
	TestEqual(TEXT("First shot after windup"), Shots, 1);
	Scene.Advance(1.2f);
	TestEqual(TEXT("Exactly five projectiles"), Shots, 5);
	TestEqual(TEXT("Each uses real collision and damage once"), InsideHealth->GetHealth(), 930.0f);
	TestTrue(TEXT("Burst ends preview"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	TestTrue(TEXT("Second burst begins"), Skills->TryActivateAbility(TEXT("Bolt"), Request).IsAccepted());
	Scene.Advance(0.25f);
	Skills->SetSkillsEnabled(false);
	const int32 ShotsAtCancel = Shots;
	Scene.Advance(1.1f);
	TestEqual(TEXT("Cancel stops remaining shots"), Shots, ShotsAtCancel);
	TestTrue(TEXT("Cancel closes burst preview"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	Scene.World->RemoveOnActorSpawnedHandler(SpawnHandle);
	Skills->SetSkillsEnabled(true);

	UWAbility* Stomp = Skills->FindAbility(TEXT("FirstBoss.FireStomp"));
	SetFloat(Stomp, TEXT("BaseCooldownSeconds"), 0);
	Inside->SetActorLocation(FVector(250, 0, 100));
	TestTrue(TEXT("Stomp accepted"), Skills->TryActivateAbility(Stomp->GetAbilityId(), Request).IsAccepted());
	Previews = Skills->GetActiveAttackTelegraphs();
	TestEqual(TEXT("Three 200cm cells use a 300cm half extent"), Previews[0].Footprint.Extent.X, 300.0);
	TestEqual(TEXT("No fire before impact"), CountTiles(Scene.World), 0);
	Scene.Advance(1.05f);
	TestEqual(TEXT("Impact creates nine independent surfaces"), CountTiles(Scene.World), 9);
	TestEqual(TEXT("Active phase sent"), Skills->GetActiveAttackTelegraphs()[0].Phase, EWAttackPhase::Active);
	const float AfterImpact = InsideHealth->GetHealth();
	TestTrue(TEXT("Active hazard damages"), AfterImpact < 930);
	FGameplayTagContainer Water;
	Water.AddTag(WSkillElementTags::Water);
	AWTemporaryFireTile* CenterTile = nullptr;
	for (TActorIterator<AWTemporaryFireTile> It(Scene.World); It; ++It)
	{
		if (It->GetActorLocation().Equals(FVector(250, 0, 100), 1))
			CenterTile = *It;
	}
	if (!TestNotNull(TEXT("Center tile exists"), CenterTile))
		return false;
	TestEqual(TEXT("Actual tile collision has the advertised 200cm width"),
		CastChecked<UPrimitiveComponent>(CenterTile->GetRootComponent())->Bounds.BoxExtent.X, 100.0);
	auto* Fire = CenterTile->FindComponentByClass<UWStatusEffectComponent>()->FindPart(TEXT("Body"));
	TestEqual(TEXT("No spread from short-lived fire"), Fire->SpreadSettings.IgnitionProbability, 0.0f);
	TestTrue(TEXT("Existing water suppression extinguishes tile"), Fire->TryApplySkillSuppression(Water, 100) > 0);
	TestEqual(TEXT("Suppression also removes the cell from the visual contract"), Skills->GetActiveAttackTelegraphs()[0].SubAreas.Num(), 8);
	Scene.Advance(0.6f);
	TestEqual(TEXT("Extinguished cell stops damaging immediately"), InsideHealth->GetHealth(), AfterImpact);
	Scene.Advance(2.1f);
	TestEqual(TEXT("Expiry removes all nine actors and their presentation"), CountTiles(Scene.World), 0);
	TestTrue(TEXT("Expiry removes active hazard preview"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	TestEqual(TEXT("No damage after expiry"), InsideHealth->GetHealth(), AfterImpact);
	TestTrue(TEXT("Stomp restarts"), Skills->TryActivateAbility(Stomp->GetAbilityId(), Request).IsAccepted());
	Scene.Advance(1.05f);
	TestEqual(TEXT("Restart has fresh nine tiles"), CountTiles(Scene.World), 9);
	Skills->CancelAllAbilities();
	TestEqual(TEXT("Active cancel immediately removes fire and danger"), CountTiles(Scene.World), 0);
	Scene.Advance(3.0f);
	TestEqual(TEXT("Old expiry cannot resurrect tiles"), CountTiles(Scene.World), 0);
	TestFalse(TEXT("No active execution survives cancel"), Skills->HasActiveAbility());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFirstBossAITest, "ProjectW.Skills.FirstBossAI",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWFirstBossAITest::RunTest(const FString& Parameters)
{
	UClass* BossClass = LoadClass<AWCombatTarget>(nullptr, TEXT("/Game/Actors/AI/FirstBoss/BP_FirstBoss.BP_FirstBoss_C"));
	if (!TestNotNull(TEXT("Saved boss blueprint"), BossClass))
		return false;
	FWSkillTestWorld Scene(true);
	Scene.World->CreateAISystem();
	const FTransform Spawn(FRotator::ZeroRotator, FVector(0, 0, 100));
	auto* Boss = Scene.World->SpawnActorDeferred<AWCombatTarget>(BossClass, Spawn);
	Boss->FinishSpawning(Spawn);
	Boss->GetCharacterMovement()->DisableMovement();
	Boss->SetAgentEnabled(true);
	auto* AI = Cast<AWAIController>(Boss->GetController());
	if (!TestNotNull(TEXT("Boss uses common controller"), AI))
		return false;
	// 실제 인지 획득/내비게이션 체감은 사용자 플레이에서 확인한다. 이 검사는 세 패턴 선택 경계만 확인한다.
	AI->GetBrainComponent()->StopLogic(TEXT("Observe configured attacks"));
	AActor* Target = MakeTarget(Scene.World, FVector(350, 0, 100));
	AI->GetAIPerceptionComponent()->RegisterStimulus(Target, FAIStimulus(*GetDefault<UAISense_Sight>(),
		1.0f, Target->GetActorLocation(), Boss->GetActorLocation()));
	AI->GetAIPerceptionComponent()->ProcessStimuli();
	auto* Skills = Boss->FindComponentByClass<UWSkillComponent>();
	TestTrue(TEXT("Common AI selects configured explosion"), AI->TryExecuteAction(EWAIAction::EngageHostile));
	if (!TestEqual(TEXT("One preparing explosion"), Skills->GetActiveAttackTelegraphs().Num(), 1))
		return false;
	TestEqual(TEXT("First pattern is explosion"), Skills->GetActiveAttackTelegraphs()[0].AbilityId, FName(TEXT("FirstBoss.Explosion")));
	Scene.Advance(1.3f);
	TestTrue(TEXT("Common AI selects burst next"), AI->TryExecuteAction(EWAIAction::EngageHostile));
	if (!TestEqual(TEXT("One preparing burst"), Skills->GetActiveAttackTelegraphs().Num(), 1))
		return false;
	TestEqual(TEXT("Second pattern is burst"), Skills->GetActiveAttackTelegraphs()[0].AbilityId, FName(TEXT("FirstBoss.Burst")));
	const int32 Count = Skills->GetActiveAttackTelegraphs()[0].RepeatCount;
	TestTrue(TEXT("Content burst rolls three to five shots"), Count >= 3 && Count <= 5);
	Scene.Advance(2.4f);
	TestTrue(TEXT("Common AI selects stomp next"), AI->TryExecuteAction(EWAIAction::EngageHostile));
	if (!TestEqual(TEXT("One preparing stomp"), Skills->GetActiveAttackTelegraphs().Num(), 1))
		return false;
	TestEqual(TEXT("Third pattern is stomp"), Skills->GetActiveAttackTelegraphs()[0].AbilityId, FName(TEXT("FirstBoss.FireStomp")));
	Scene.Advance(1.05f);
	TestEqual(TEXT("Saved stomp creates nine fire surfaces"), CountTiles(Scene.World), 9);
	UGameplayStatics::ApplyDamage(Boss, 10000, nullptr, Target, nullptr);
	TestTrue(TEXT("Death follows common health path"), Boss->FindComponentByClass<UWHealthComponent>()->IsDead());
	TestEqual(TEXT("Death removes active fire immediately"), CountTiles(Scene.World), 0);
	TestTrue(TEXT("Death closes common telegraph"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	Scene.Advance(3);
	TestFalse(TEXT("Dead AI cannot start another pattern"), AI->TryExecuteAction(EWAIAction::EngageHostile));
	return true;
}
#endif
