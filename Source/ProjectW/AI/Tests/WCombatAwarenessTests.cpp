// Copyright (C) 2026 TeamW. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS

#include "ProjectW/AbilitySystem/Tests/WSkillTestWorld.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BTCompositeNode.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

namespace
{
	AActor* AwarenessTestBox(UWorld* World, const FVector& Location, const FVector& Extent)
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Actor->SetActorLocation(Location);
		return Actor;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWCombatAwarenessTest, "ProjectW.AI.ProximityAndElite",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWCombatAwarenessTest::RunTest(const FString& Parameters)
{
	// 인지 후보만 주입하고 실제 벽/거리/피해/타이머를 사용한다. 자연 시야 획득과 전투 감각은 사용자 확인 대상이다.
	FWSkillTestWorld Scene(true);
	Scene.World->CreateAISystem();
	AwarenessTestBox(Scene.World, FVector(0, 0, -20), FVector(3000, 3000, 20));
	auto* Profile = LoadObject<UWAIAgentProfile>(nullptr, TEXT("/Game/AI/FirstMission/DA_FM_EliteCharge.DA_FM_EliteCharge"));
	UClass* ChargeClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Charge/AS_FirstMissionEliteCharge.AS_FirstMissionEliteCharge_C"));
	UClass* ComboClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Charge/AS_FirstMissionEliteCombo.AS_FirstMissionEliteCombo_C"));
	if (!TestTrue(TEXT("Saved elite definitions available"), Profile && ChargeClass && ComboClass))
		return false;
	TestTrue(TEXT("Saved common tree has service and three priority branches"), Profile->BehaviorTree && Profile->BehaviorTree->RootNode &&
		Profile->BehaviorTree->RootNode->Services.Num() == 1 && Profile->BehaviorTree->RootNode->Children.Num() == 3 &&
		Profile->BehaviorTree->RootNode->Children[0].Decorators.Num() == 1 && Profile->BehaviorTree->RootNode->Children[1].Decorators.Num() == 1);
	auto* Agent = Scene.World->SpawnActorDeferred<AWAICharacter>(AWAICharacter::StaticClass(), FTransform(FVector(0, 0, 96)));
	Agent->Profile = Profile;
	Agent->FindComponentByClass<UWHealthComponent>()->MaxHealth = 500;
	Agent->FinishSpawning(FTransform(FVector(0, 0, 96)));
	auto* AI = CastChecked<AWAIController>(Agent->GetController());
	AI->GetBrainComponent()->StopLogic(TEXT("Observe deterministic perception and attack requests"));
	auto* Skills = Agent->FindComponentByClass<UWSkillComponent>();
	TestTrue(TEXT("Common component equips both saved attacks"), Skills->TryEquipAbility(EWAbilitySlot::SpecialAttack, ChargeClass) && Skills->TryEquipAbility(EWAbilitySlot::BasicAttack, ComboClass));
	Scene.Advance(0.1f);
	const FVector Origin = Agent->GetActorLocation();
	AActor* Target = AwarenessTestBox(Scene.World, Origin - FVector(750, 0, 0), FVector(25, 25, 60));
	auto* TargetBody = CastChecked<UPrimitiveComponent>(Target->GetRootComponent());
	TargetBody->SetCollisionObjectType(ECC_Pawn);
	TargetBody->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	auto* Team = NewObject<UWCombatTeamComponent>(Target);
	Target->AddInstanceComponent(Team);
	Team->RegisterComponent();
	auto* Health = NewObject<UWHealthComponent>(Target);
	Target->AddInstanceComponent(Health);
	Health->MaxHealth = 500;
	Health->RegisterComponent();
	auto Sense = [&]()
	{
		AI->GetAIPerceptionComponent()->RegisterStimulus(Target, FAIStimulus(*GetDefault<UAISense_Sight>(), 1,
			Target->GetActorLocation(), Agent->GetActorLocation()));
		AI->GetAIPerceptionComponent()->ProcessStimuli();
		AI->UpdateAwareness();
	};
	auto* Board = AI->GetBlackboardComponent();
	const auto* Sight = Cast<UAISenseConfig_Sight>(AI->GetAIPerceptionComponent()->GetSenseConfig(UAISense::GetSenseID<UAISense_Sight>()));
	TestTrue(TEXT("Native sight configured for all directions with separate acquire/lose distances"), Sight &&
		Sight->PeripheralVisionAngleDegrees == 180 && Sight->SightRadius == 900 && Sight->LoseSightRadius == 1200);
	Agent->SetActorRotation(FRotator::ZeroRotator);
	AI->UpdateAwareness();
	TestTrue(TEXT("Rear outer-zone candidate alerts without entering combat"), Board->GetValueAsObject(TEXT("AlertTarget")) == Target && !Board->GetValueAsObject(TEXT("HostileTarget")));
	AI->TryExecuteAction(EWAIAction::WatchHostile);
	TestTrue(TEXT("Alert turns toward rear candidate without attacking"), !Skills->HasActiveAbility() && FMath::Abs(Agent->GetActorRotation().Yaw) > 1);
	Target->SetActorLocation(Origin - FVector(500, 0, 0));
	Sense();
	TestTrue(TEXT("Inner zone confirms combat"), Board->GetValueAsObject(TEXT("HostileTarget")) == Target);
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	TestTrue(TEXT("Far target chooses charge"), Skills->FindAbility(TEXT("FirstMission.EliteCharge"))->GetState() == EWAbilityState::Preparing);
	const uint64 ChargeExecution = Skills->FindAbility(TEXT("FirstMission.EliteCharge"))->GetActiveExecutionId();
	Target->SetActorLocation(Origin - FVector(150, 0, 0));
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	TestTrue(TEXT("Distance change does not replace an active pattern"), Skills->FindAbility(TEXT("FirstMission.EliteCharge"))->GetActiveExecutionId() == ChargeExecution);
	Skills->CancelAllAbilities();
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	auto* Combo = Skills->FindAbility(TEXT("FirstMission.EliteCombo"));
	if (!TestTrue(TEXT("Near target chooses combo"), Combo && Combo->GetState() == EWAbilityState::Preparing))
		return false;
	TestTrue(TEXT("Combo preview uses the actual sector"), Skills->GetActiveAttackTelegraphs().Num() == 1 && Skills->GetActiveAttackTelegraphs()[0].Footprint.Shape == EWAttackShape::Sector);
	Scene.Advance(0.5f);
	TestEqual(TEXT("First strike applies eight damage once"), Health->GetHealth(), 492.f);
	Scene.Advance(0.55f);
	TestEqual(TEXT("Second strike uses same execution"), Health->GetHealth(), 484.f);
	Scene.Advance(0.55f);
	TestEqual(TEXT("Third strike completes three hit combo"), Health->GetHealth(), 476.f);
	TestTrue(TEXT("Combo leaves counterattack recovery and no hazard preview"), Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty());
	Scene.Advance(1);
	TestTrue(TEXT("Combo recovery releases movement and execution"), !Skills->HasActiveAbility() && Agent->GetCharacterMovement()->IsMovingOnGround());
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	TestFalse(TEXT("Near target waits for the combo cooldown and does not point-blank charge"), Skills->HasActiveAbility());
	Target->SetActorLocation(Origin - FVector(800, 0, 0));
	Sense();
	TestTrue(TEXT("Combat retention avoids toggling at the enter distance"), Board->GetValueAsObject(TEXT("HostileTarget")) == Target);
	Target->SetActorLocation(Origin - FVector(1300, 0, 0));
	Sense();
	TestTrue(TEXT("Outside release range clears both states"), !Board->GetValueAsObject(TEXT("HostileTarget")) && !Board->GetValueAsObject(TEXT("AlertTarget")));
	Target->SetActorLocation(Origin - FVector(750, 0, 0));
	AActor* Wall = AwarenessTestBox(Scene.World, Origin - FVector(350, 0, 0), FVector(20, 300, 150));
	Sense();
	TestTrue(TEXT("Even a stale sight candidate behind a real wall cannot alert or attack"), !Board->GetValueAsObject(TEXT("HostileTarget")) && !Board->GetValueAsObject(TEXT("AlertTarget")));
	Wall->Destroy();
	AI->GetAIPerceptionComponent()->ForgetAll();
	AI->UpdateAwareness();
	UGameplayStatics::ApplyDamage(Agent, 5, nullptr, Target, nullptr);
	TestTrue(TEXT("Approved rear damage immediately confirms source"), Board->GetValueAsObject(TEXT("HostileTarget")) == Target);
	Agent->SetAgentEnabled(false);
	TestTrue(TEXT("Disable forgets perception state and execution"), !Board->GetValueAsObject(TEXT("HostileTarget")) && !Board->GetValueAsObject(TEXT("AlertTarget")) && !Skills->HasActiveAbility());
	Agent->SetAgentEnabled(true);
	AI->GetBrainComponent()->StopLogic(TEXT("Observe combo cancellation"));
	Scene.Advance(1.2f);
	Target->SetActorLocation(Agent->GetActorLocation() - FVector(150, 0, 0));
	Sense();
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	TestTrue(TEXT("Second combo begins after cooldown"), Combo->GetState() == EWAbilityState::Preparing);
	const float BeforeCancel = Health->GetHealth();
	Agent->FindComponentByClass<UWStatusEffectComponent>()->FindPart(TEXT("Body"))->RefreshStatus(TEXT("Frozen"), Target, -1, 0.3f);
	Scene.Advance(0.8f);
	TestTrue(TEXT("Frozen cancels combo timers preview and movement without stale strikes"), !Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty() &&
		!Agent->FindComponentByClass<UWStatusCharacterMovement>()->HasActionMovement() && Combo->GetActiveExecutionId() == 0 && Health->GetHealth() == BeforeCancel);
	AI->TryExecuteAction(EWAIAction::EngageHostile);
	UGameplayStatics::ApplyDamage(Agent, 10000, nullptr, Target, nullptr);
	Scene.Advance(1);
	TestTrue(TEXT("Death cleans combo and perception while movement remains disabled"), Agent->FindComponentByClass<UWHealthComponent>()->IsDead() && !Skills->HasActiveAbility() &&
		Skills->GetActiveAttackTelegraphs().IsEmpty() && Agent->GetCharacterMovement()->MovementMode == MOVE_None && !Board->GetValueAsObject(TEXT("AlertTarget")));
	return true;
}
#endif
