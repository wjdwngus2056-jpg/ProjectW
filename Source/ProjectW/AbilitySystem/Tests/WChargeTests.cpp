// Copyright (C) 2026 TeamW. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS

#include "WSkillTestWorld.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Charge.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

namespace
{
	void SetChargeFloat(UObject* Object, FName Name, float Value)
	{
		FindFProperty<FFloatProperty>(Object->GetClass(), Name)->SetPropertyValue_InContainer(Object, Value);
	}

	AActor* MakeChargeBox(UWorld* World, const FVector& Position, const FVector& Extent)
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Actor->SetActorLocation(Position);
		return Actor;
	}

	AActor* MakeChargeVictim(UWorld* World, const FVector& Position)
	{
		AActor* Target = MakeChargeBox(World, Position, FVector(28, 28, 60));
		auto* Body = CastChecked<UPrimitiveComponent>(Target->GetRootComponent());
		Body->SetCollisionObjectType(ECC_Pawn);
		// 이동 중 여러 구간에서 겹치게 하여 같은 시전의 1회 제한을 실제로 검사한다.
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		auto* Duplicate = NewObject<UBoxComponent>(Target);
		Target->AddInstanceComponent(Duplicate);
		Duplicate->SetupAttachment(Body);
		Duplicate->SetBoxExtent(FVector(28, 28, 60));
		Duplicate->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Duplicate->SetCollisionObjectType(ECC_Pawn);
		Duplicate->SetCollisionResponseToAllChannels(ECR_Overlap);
		Duplicate->RegisterComponent();
		auto* Team = NewObject<UWCombatTeamComponent>(Target);
		Target->AddInstanceComponent(Team);
		Team->TeamId = 1;
		Team->RegisterComponent();
		auto* Health = NewObject<UWHealthComponent>(Target);
		Target->AddInstanceComponent(Health);
		Health->MaxHealth = 100;
		Health->RegisterComponent();
		return Target;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWChargeExecutionTest, "ProjectW.Skills.ChargeExecution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWChargeExecutionTest::RunTest(const FString& Parameters)
{
	// 한 검사 월드의 실제 캡슐·타이머·피해·상태 수명을 사용한다. 사용자 플레이와 저장은 다루지 않는다.
	FWSkillTestWorld Scene(true);
	Scene.World->CreateAISystem();
	MakeChargeBox(Scene.World, FVector(0, 0, -20), FVector(3000, 3000, 20));
	auto* Character = Scene.World->SpawnActorDeferred<AWAICharacter>(AWAICharacter::StaticClass(), FTransform(FVector(0, 0, 96)));
	Character->Profile = NewObject<UWAIAgentProfile>();
	Character->FindComponentByClass<UWHealthComponent>()->MaxHealth = 200;
	Character->FinishSpawning(FTransform(FVector(0, 0, 96)));
	auto* Skills = Character->FindComponentByClass<UWSkillComponent>();
	auto* Movement = CastChecked<UWStatusCharacterMovement>(Character->GetCharacterMovement());
	auto* Effects = Character->FindComponentByClass<UWStatusEffectComponent>();
	TestTrue(TEXT("Charge equips through common skill path"), Skills->TryEquipAbility(EWAbilitySlot::SpecialAttack, UWAbility_Charge::StaticClass()));
	auto* Charge = Skills->FindAbility(TEXT("Charge"));
	if (!Charge)
		return false;
	SetChargeFloat(Charge, TEXT("WindupSeconds"), 0.2f);
	SetChargeFloat(Charge, TEXT("BaseCooldownSeconds"), 0);
	SetChargeFloat(Charge, TEXT("RecoverySeconds"), 0.4f);
	Scene.Advance(0.1f);
	const FVector Origin = Character->GetActorLocation();
	FWAbilityContext Aim;
	Aim.AimDirection = FVector::ForwardVector;
	AActor* Victim = MakeChargeVictim(Scene.World, Origin + FVector(350, 0, 0));
	auto* VictimHealth = Victim->FindComponentByClass<UWHealthComponent>();
	const auto First = Skills->TryActivateAbility(TEXT("Charge"), Aim);
	TestTrue(TEXT("Charge begins"), First.IsAccepted());
	TestTrue(TEXT("Movement belongs to this execution"), Movement->OwnsActionMovement(Charge, First.ExecutionId));
	TestFalse(TEXT("New skill cannot overlap movement ownership"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	const auto Previews = Skills->GetActiveAttackTelegraphs();
	if (!TestEqual(TEXT("One preview"), Previews.Num(), 1))
		return false;
	Victim->SetActorLocation(Origin + FVector(350, 250, 0));
	Scene.Advance(0.1f);
	TestTrue(TEXT("No windup movement"), Character->GetActorLocation().Equals(Origin, 1));
	TestTrue(TEXT("Original preview stays fixed after target dodge"), Skills->GetActiveAttackTelegraphs()[0].Footprint.Origin.Equals(Previews[0].Footprint.Origin));
	Scene.Advance(0.85f);
	TestEqual(TEXT("Dodged target receives no damage"), VictimHealth->GetHealth(), 100.f);
	TestTrue(TEXT("Charge moved straight along original direction"), Character->GetActorLocation().X > Origin.X + 690 && FMath::Abs(Character->GetActorLocation().Y - Origin.Y) < 1);
	TestTrue(TEXT("Recovery still locks movement and attacks"), Skills->HasActiveAbility() && Movement->HasActionMovement());
	TestTrue(TEXT("Recovery has no dangerous preview"), Skills->GetActiveAttackTelegraphs().IsEmpty());
	const FVector RecoveryLocation = Character->GetActorLocation();
	UGameplayStatics::ApplyDamage(Character, 5, nullptr, Victim, nullptr);
	TestEqual(TEXT("Counterattack damage remains enabled"), Character->FindComponentByClass<UWHealthComponent>()->GetHealth(), 195.f);
	Scene.Advance(0.5f);
	TestTrue(TEXT("Recovery ends at rest and restores walking"), !Skills->HasActiveAbility() && !Movement->HasActionMovement() && Movement->IsMovingOnGround() && Character->GetActorLocation().Equals(RecoveryLocation, 2));

	Character->SetActorLocation(Origin);
	Victim->SetActorLocation(Origin + FVector(350, 0, 0));
	TestTrue(TEXT("Contact charge begins"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	Scene.Advance(1.4f);
	TestEqual(TEXT("Multiple components and steps damage once"), VictimHealth->GetHealth(), 82.f);
	TestTrue(TEXT("Normal finish resets execution ID"), Charge->GetActiveExecutionId() == 0);

	Character->SetActorLocation(Origin);
	Victim->SetActorLocation(Origin + FVector(1200, 0, 0));
	AActor* Wall = MakeChargeBox(Scene.World, Origin + FVector(240, 0, 0), FVector(15, 300, 150));
	TestTrue(TEXT("Near wall charge begins"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	const auto WallPreview = Skills->GetActiveAttackTelegraphs()[0];
	TestTrue(TEXT("Preview travel is cut before the wall"), WallPreview.Footprint.Extent.X * 2 - 220 < 240);
	Scene.Advance(0.5f);
	TestTrue(TEXT("Wall stops actual capsule and enters recovery"), Character->GetActorLocation().X < Origin.X + 200 && Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty());
	Skills->CancelAllAbilities();
	Wall->Destroy();
	Character->SetActorLocation(Origin);
	TestTrue(TEXT("Late obstacle charge begins"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	Scene.Advance(0.25f);
	Wall = MakeChargeBox(Scene.World, Origin + FVector(260, 0, 0), FVector(15, 300, 150));
	Scene.Advance(0.25f);
	TestTrue(TEXT("New obstacle ends swept motion early with recovery"), Character->GetActorLocation().X < Origin.X + 220 && Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty());
	Skills->CancelAllAbilities();
	TestTrue(TEXT("Recovery cancellation releases ownership"), !Movement->HasActionMovement() && Charge->GetActiveExecutionId() == 0);
	Wall->Destroy();
	Character->SetActorLocation(Origin);
	TestTrue(TEXT("Moving cancellation charge begins"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	Scene.Advance(0.3f);
	Skills->CancelAllAbilities();
	const FVector CancelledLocation = Character->GetActorLocation();
	Scene.Advance(0.5f);
	TestTrue(TEXT("Active cancel stops movement and removes timer preview ID"), Character->GetActorLocation().Equals(CancelledLocation, 2) && !Movement->HasActionMovement() && Charge->GetActiveExecutionId() == 0 && Skills->GetActiveAttackTelegraphs().IsEmpty());
	Character->SetActorLocation(Origin);
	const auto Old = Skills->TryActivateAbility(TEXT("Charge"), Aim);
	Skills->CancelAllAbilities();
	TestTrue(TEXT("Preparation cancellation releases all ownership"), !Movement->HasActionMovement() && Skills->GetActiveAttackTelegraphs().IsEmpty() && Charge->GetActiveExecutionId() == 0);
	const auto New = Skills->TryActivateAbility(TEXT("Charge"), Aim);
	Movement->EndActionMovement(Charge, Old.ExecutionId);
	TestTrue(TEXT("Stale cleanup cannot release new execution"), New.ExecutionId != Old.ExecutionId && Movement->OwnsActionMovement(Charge, New.ExecutionId));
	Skills->SetSkillsEnabled(false);
	Scene.Advance(0.5f);
	TestTrue(TEXT("Mission disable clears timer preview movement and ID"), !Skills->HasActiveAbility() && !Movement->HasActionMovement() && Skills->GetActiveAttackTelegraphs().IsEmpty() && Charge->GetActiveExecutionId() == 0 && Character->GetActorLocation().Equals(Origin, 2));
	Skills->SetSkillsEnabled(true);
	TestTrue(TEXT("Freeze test starts"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	TestTrue(TEXT("Existing frozen status applies"), Effects->FindPart(TEXT("Body"))->RefreshStatus(TEXT("Frozen"), Victim, -1, 0.3f));
	TestTrue(TEXT("Frozen cancels the pending charge"), !Movement->HasActionMovement() && !Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty());
	TestFalse(TEXT("Frozen blocks a fresh charge"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	Scene.Advance(0.5f);
	TestTrue(TEXT("Status lifetime advances after cancel"), Effects->GetSpeedMultiplier() > 0);
	TestTrue(TEXT("Knockback test starts"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	Scene.Advance(0.25f);
	Character->LaunchCharacter(FVector(0, 150, 250), true, true);
	Scene.Advance(0.05f);
	TestTrue(TEXT("External knockback cancels action without overwriting Falling"), !Movement->HasActionMovement() && !Skills->HasActiveAbility() && Movement->MovementMode == MOVE_Falling);
	Scene.Advance(1);
	Character->SetActorLocation(Origin);
	Movement->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("Death test starts"), Skills->TryActivateAbility(TEXT("Charge"), Aim).IsAccepted());
	UGameplayStatics::ApplyDamage(Character, 1000, nullptr, Victim, nullptr);
	Scene.Advance(0.5f);
	TestTrue(TEXT("Death cleanup preserves disabled movement and clears execution"), Character->FindComponentByClass<UWHealthComponent>()->IsDead() && Movement->MovementMode == MOVE_None && !Movement->HasActionMovement() && !Skills->HasActiveAbility() && Skills->GetActiveAttackTelegraphs().IsEmpty() && Charge->GetActiveExecutionId() == 0);
	return true;
}
#endif
