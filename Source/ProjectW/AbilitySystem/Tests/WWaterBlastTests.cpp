// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "ProjectW/AbilitySystem/Skill/WAbility_WaterBlast.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AbilitySystem/Progression/WSkillTreeRules.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/WorldObjects/WFireSource.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "WAbilityTestTypes.h"
#include "WSkillTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWWaterBlastTest, "ProjectW.Skills.WaterBlast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWWaterBlastTest::RunTest(const FString& Parameters)
{
	UDataTable* Tree = LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Progression/DT_SkillTree.DT_SkillTree"));
	FWSkillTreeRules Rules;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("The shipped skill tree is valid"), Rules.Initialize(Tree, Errors)))
	{
		return false;
	}

	FWProgressionState Progress;
	Progress.Currency = 100;
	const FName BlastNode(TEXT("Fire.WaterBlast"));
	TestEqual(TEXT("Blast requires the Water Bolt node"), Rules.CanPurchase(Progress, BlastNode), EWProgressionResult::MissingPrerequisite);
	Progress.LearnedNodes.Add(TEXT("Fire.BasicBolt"));
	TestEqual(TEXT("Water Bolt unlocks purchase of Blast"), Rules.Purchase(Progress, BlastNode), EWProgressionResult::Accepted);
	const auto BlastClass = Rules.GetBenefits(Progress).AbilitiesByNode.FindRef(BlastNode);
	if (!TestTrue(TEXT("Learnable definition uses the common Water Blast class"), BlastClass && BlastClass->IsChildOf(UWAbility_WaterBlast::StaticClass())))
	{
		return false;
	}

	FWSkillTestWorld TestWorld(/*bUseGameMode=*/true);
	// 에디터의 빈 테스트 월드에도 일반 맵과 동일한 AI 서비스가 필요하다.
	if (!TestTrue(TEXT("Test world provides AI services"), TestWorld.World->CreateAISystem() != nullptr))
	{
		return false;
	}

	UWSkillComponent* Skills = TestWorld.AddSkills(nullptr, BlastClass);
	AActor* Owner = Skills->GetOwner();
	auto* Team = NewObject<UWCombatTeamComponent>(Owner);
	Team->TeamId = 2;
	Team->HostileTeamIds = { 1 };
	Owner->AddInstanceComponent(Team);
	Team->RegisterComponent();

	AWPlayerCharacter* Player = TestWorld.World->SpawnActor<AWPlayerCharacter>(FVector(470, 0, 100), FRotator::ZeroRotator);
	Player->GetCharacterMovement()->DisableMovement();
	const UWHealthComponent* Health = Player->FindComponentByClass<UWHealthComponent>();
	const float InitialHealth = Health->GetHealth();
	AWAbilityDamageTestTarget* Wall = TestWorld.World->SpawnActor<AWAbilityDamageTestTarget>(FVector(200, 0, 100), FRotator::ZeroRotator);
	AWFireSource* Fire = TestWorld.World->SpawnActor<AWFireSource>(FVector(0, 450, 100), FRotator::ZeroRotator);
	TestTrue(TEXT("Fire sample starts burning"), Fire->FindComponentByClass<UWFireStateComponent>()->TryIgnite());
	const float InitialFire = Fire->GetIntensity();

	// 실제 에셋을 장착하고 유지 중에 입력 공급자의 조준 값을 바꾼다.
	FVector Point = Player->GetActorLocation();
	FWAbilityContext Request;
	Request.AimDirection = FVector::ForwardVector;
	Request.bHasAimLocation = true;
	Request.AimLocation = Point;
	Request.AimSource = FWReadAbilityAim::CreateLambda([&Point](FWAbilityAim& OutAim)
	{
		OutAim.AimDirection = FVector::ForwardVector;
		OutAim.bHasAimLocation = true;
		OutAim.AimLocation = Point;
		return true;
	});
	const FWAbilityRequestResult Execution = Skills->TryActivateSlot(EWAbilitySlot::SpecialAttack, Request);
	TestTrue(TEXT("Held Water Blast begins"), Execution.IsAccepted());
	const auto* Beam = Owner->FindComponentByClass<UStaticMeshComponent>();
	TestTrue(TEXT("Beam presentation stops at the first wall"), Beam && Beam->Bounds.GetBox().Max.X <= 181.0);
	TestWorld.Advance(0.3f);
	TestEqual(TEXT("Wall blocks all player damage"), Health->GetHealth(), InitialHealth);
	TestEqual(TEXT("Wall does not receive combat damage"), Wall->HitCount, 0);

	Point = Fire->GetActorLocation();
	TestWorld.Advance(0.31f);
	TestTrue(TEXT("Changing aim suppresses the newly contacted fire"), Fire->GetIntensity() < InitialFire);
	Wall->Destroy();
	Point = Player->GetActorLocation();
	TestWorld.Advance(0.47f);
	Skills->ReleaseSlot(EWAbilitySlot::SpecialAttack, Execution.ExecutionId);
	const float ReleasedHealth = Health->GetHealth();
	TestTrue(TEXT("Damage tracks contact duration at approximately 30 per second"),
		FMath::IsNearlyEqual(InitialHealth - ReleasedHealth, 30.0f * 0.47f, 1.5f));
	TestNull(TEXT("Release destroys the beam component"), Owner->FindComponentByClass<UStaticMeshComponent>());
	TestWorld.Advance(0.4f);
	TestEqual(TEXT("Release stops future damage"), Health->GetHealth(), ReleasedHealth);

	TestWorld.Advance(Skills->GetCooldownRemaining(TEXT("WaterBlast")) + 0.1f);
	Point = Fire->GetActorLocation();
	const float BeforeCancel = Fire->GetIntensity();
	TestTrue(TEXT("Cooled-down Blast can start again"), Skills->TryActivateSlot(EWAbilitySlot::SpecialAttack, Request).IsAccepted());
	Skills->SetSkillsEnabled(false);
	TestWorld.Advance(0.2f);
	TestEqual(TEXT("Disabling skills clears pending suppression"), Fire->GetIntensity(), BeforeCancel);
	TestNull(TEXT("Cancellation destroys the beam component"), Owner->FindComponentByClass<UStaticMeshComponent>());
	Owner->Destroy();

	// AI는 실제 프로필과 특수 슬롯에서 같은 정의를 선택한다. 커서 공급자는 필요 없다.
	UClass* EnemyClass = LoadClass<AWAICharacter>(nullptr,
		TEXT("/Game/Actors/AI/Prototype/BP_PrototypeWaterBlastThreat.BP_PrototypeWaterBlastThreat_C"));
	if (!TestNotNull(TEXT("Water Blast AI prototype"), EnemyClass))
	{
		return false;
	}

	AWAICharacter* Enemy = TestWorld.World->SpawnActor<AWAICharacter>(EnemyClass, FVector(0, 0, 160), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("AI prototype spawns"), Enemy))
	{
		return false;
	}
	Enemy->GetCharacterMovement()->DisableMovement();
	AWAIController* Controller = Cast<AWAIController>(Enemy->GetController());
	if (!TestNotNull(TEXT("AI prototype is possessed"), Controller) || !TestNotNull(TEXT("AI profile"), Enemy->GetProfile()))
	{
		return false;
	}

	UAIPerceptionComponent* Perception = Controller->GetAIPerceptionComponent();
	if (!TestNotNull(TEXT("AI prototype initializes its behavior tree"), Controller->GetBlackboardComponent()) ||
		!TestTrue(TEXT("AI sight sense is registered"), UAISense::GetSenseID<UAISense_Sight>().IsValid()))
	{
		return false;
	}
	Perception->RegisterStimulus(Player, FAIStimulus(*GetDefault<UAISense_Sight>(), 1.0f, Player->GetActorLocation(), Enemy->GetActorLocation()));
	Perception->ProcessStimuli();
	TestTrue(TEXT("AI combat action accepts a special attack"), Controller->TryExecuteAction(EWAIAction::EngageHostile));
	const auto* EnemyAbility = Enemy->FindComponentByClass<UWSkillComponent>()->GetEquippedAbility(EWAbilitySlot::SpecialAttack);
	if (!TestNotNull(TEXT("AI equips Water Blast"), EnemyAbility))
	{
		return false;
	}
	TestEqual(TEXT("AI begins a committed channel"), EnemyAbility->GetState(), EWAbilityState::Committed);
	TestWorld.Advance(Enemy->GetProfile()->SkillHoldSeconds + 0.15f);
	TestEqual(TEXT("AI channel ends at its profile hold limit"), EnemyAbility->GetState(), EWAbilityState::Idle);
	TestTrue(TEXT("AI beam hits the player at a different height"), Health->GetHealth() < ReleasedHealth);
	return true;
}

#endif
