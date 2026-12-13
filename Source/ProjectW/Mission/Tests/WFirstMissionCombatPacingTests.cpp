// Copyright (C) 2026 TeamW. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WEliteRuneRewardComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"

namespace
{
	/** 실제 저장 맵의 활성화·일반 무리 명중·최초 사망과 목표/엘리트 경계만 검사한다. */
	class FWFirstMissionCombatPacingFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWFirstMissionCombatPacingFlow(FAutomationTestBase* InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Combat pacing timed out at stage %d"), Stage));
				return true;
			}
			UWorld* World = nullptr;
			for (const auto& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					World = Context.World();
			}
			auto* State = World ? World->GetGameState<AWMissionGameState>() : nullptr;
			auto* Player = World ? Cast<AWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			if (!State || !Player)
				return false;
			if (State->HasResult())
			{
				Test->AddError(TEXT("Actual first mission failed before combat validation"));
				return true;
			}
			if (State->GetPhase() != EWMissionPhase::InProgress)
				return false;
			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			if (Stage == 0)
			{
				// 지정 적은 InProgress 전환 다음 Actor 틱에서 목표의 개방 조건을 확인한다.
				for (TActorIterator<AWAICharacter> It(World); It; ++It)
				{
					if (!It->IsAgentEnabled())
						return false;
				}
				Test->TestEqual(TEXT("Original required objective count"), State->GetRequiredObjectives(), 4);
				Test->TestEqual(TEXT("Original objectives start incomplete"), State->GetCompletedObjectives(), 0);
				int32 Active = 0;
				for (TActorIterator<AWAICharacter> It(World); It; ++It)
				{
					auto* Health = It->FindComponentByClass<UWHealthComponent>();
					auto* Reward = It->FindComponentByClass<UWEliteRuneRewardComponent>();
					if (It->IsAgentEnabled())
						++Active;
					if (Reward->bElite)
					{
						Elite = *It;
						Test->TestEqual(TEXT("Elite HP preserved"), Health->MaxHealth, 60.f);
					}
					else
					{
						Normals.Add(*It);
						Test->TestEqual(TEXT("Normal HP from saved instance/BP"), Health->GetHealth(), 20.f);
						if (!It->FindComponentByClass<UWMissionObjectiveComponent>())
							Optional.Add(*It);
					}
					// 재현을 위해 판단/이동만 멈춘다. 활성·피해·스킬 수신 조건은 실제 미션 상태를 유지한다.
					if (auto* AI = Cast<AAIController>(It->GetController()))
					{
						Test->TestTrue(TEXT("Saved profile started its behavior tree"), AI->GetBrainComponent() && AI->GetBrainComponent()->IsRunning());
						AI->StopMovement();
						if (AI->GetBrainComponent())
							AI->GetBrainComponent()->StopLogic(TEXT("Combat pacing deterministic inspection"));
					}
					It->GetCharacterMovement()->DisableMovement();
				}
				if (Active != 13 || Normals.Num() != 12 || Optional.Num() != 10 || !Elite.IsValid())
				{
					Test->AddError(FString::Printf(TEXT("Expected active=13 normal=12 optional=10; got %d/%d/%d"), Active, Normals.Num(), Optional.Num()));
					return true;
				}
				Player->GetCharacterMovement()->DisableMovement();
				// 배치된 적은 이동시키지 않는다. 현재 배치에서 세 체 이상 맞힐 실제 물 구체와 시전자 위치를 찾는다.
				FVector Center, Caster;
				if (!FindPulse(World, Player, Center, Caster))
				{
					Test->AddError(TEXT("No accessible three-target pulse in actual seeded placement"));
					return true;
				}
				Player->SetActorLocation(Caster, false, nullptr, ETeleportType::TeleportPhysics);
				FWAbilityContext Aim;
				Aim.bHasAimLocation = true;
				Aim.AimLocation = Center - FVector(0, 0, 3);
				Aim.AimSurfaceNormal = FVector::UpVector;
				Aim.AimDirection = (Center - Caster).GetSafeNormal();
				if (!Test->TestTrue(TEXT("Equipped base WaterPulse accepted"), Skills->TryActivateAbility(TEXT("PrototypeAreaPulse"), Aim).IsAccepted()))
					return true;
				int32 Dead = 0;
				for (const auto& Enemy : Normals)
				{
					if (Enemy->FindComponentByClass<UWHealthComponent>()->IsDead())
					{
						++Dead;
						Test->TestFalse(TEXT("Dead agent disabled"), Enemy->IsAgentEnabled());
						Test->TestEqual(TEXT("Corpse releases walking capsule"), Enemy->GetCapsuleComponent()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
					}
				}
				Test->TestTrue(TEXT("One actual pulse killed at least three normals"), Dead >= 3);
				UE_LOG(LogTemp, Log, TEXT("CombatPacing ActualPulseKills=%d Center=%s"), Dead, *Center.ToString());
				// 새 일반 적의 사망은 목표/보상을 만들지 않는다. 기존 지정 적의 실제 사망만 집계된다.
				int32 DesignatedDead = 0;
				for (TActorIterator<AWAICharacter> It(World); It; ++It)
				{
					if (It->FindComponentByClass<UWMissionObjectiveComponent>() && It->FindComponentByClass<UWHealthComponent>()->IsDead())
						++DesignatedDead;
				}
				Test->TestEqual(TEXT("Only designated deaths change progress"), State->GetCompletedObjectives(), DesignatedDead);
				for (TActorIterator<AWRuneRewardPickup> It(World); It; ++It)
					Test->AddError(TEXT("Normal pulse unexpectedly created an elite reward"));
				// 남은 추가 일반 적 하나는 실제 볼트 두 번으로 처치한다.
				for (const auto& Enemy : Optional)
				{
					if (!Enemy->FindComponentByClass<UWHealthComponent>()->IsDead() && FindBoltOrigin(World, Player, Enemy.Get(), Caster))
					{
						BoltTarget = Enemy;
						Player->SetActorLocation(Caster, false, nullptr, ETeleportType::TeleportPhysics);
						break;
					}
				}
				if (!Test->TestTrue(TEXT("Living optional normal has clear bolt lane"), BoltTarget.IsValid()))
					return true;
				ProgressBeforeBolt = State->GetCompletedObjectives();
				Stage = 1;
			}
			if (Stage == 1 || Stage == 3)
			{
				FWAbilityContext Aim;
				Aim.TargetActor = BoltTarget.Get();
				Aim.bHasAimLocation = true;
				Aim.AimLocation = BoltTarget->GetActorLocation();
				Aim.AimDirection = (Aim.AimLocation - Player->GetActorLocation()).GetSafeNormal();
				if (!Test->TestTrue(TEXT("Actual base bolt request accepted"), Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim).IsAccepted()))
					return true;
				++Stage;
				NextAction = FPlatformTime::Seconds() + 1;
				return false;
			}
			if (FPlatformTime::Seconds() < NextAction)
				return false;
			if (Stage == 2)
			{
				Test->TestEqual(TEXT("One base bolt leaves ten HP"), BoltTarget->FindComponentByClass<UWHealthComponent>()->GetHealth(), 10.f);
				Stage = 3;
				return false;
			}
			Test->TestTrue(TEXT("Two base bolts kill optional normal"), BoltTarget->FindComponentByClass<UWHealthComponent>()->IsDead());
			Test->TestEqual(TEXT("Optional deaths do not increase mandatory count"), State->GetCompletedObjectives(), ProgressBeforeBolt);
			Test->TestTrue(TEXT("Elite survives normal clear"), Elite->IsAgentEnabled() && !Elite->FindComponentByClass<UWHealthComponent>()->IsDead());
			UE_LOG(LogTemp, Log, TEXT("CombatPacing Active=13 Optional=10 BoltHits=2 Required=4 Passed"));
			return true;
		}

	private:
		bool FindPulse(UWorld* World, AWPlayerCharacter* Player, FVector& Center, FVector& Caster) const
		{
			for (int32 I = 0; I < Normals.Num(); ++I)
			{
				for (int32 J = I + 1; J < Normals.Num(); ++J)
				{
					Center = (Normals[I]->GetActorLocation() + Normals[J]->GetActorLocation()) * 0.5;
					Center.Z = 3;
					TArray<FOverlapResult> Hits;
					World->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(200));
					TSet<AActor*> Targets;
					for (const auto& Hit : Hits)
					{
						auto* Enemy = Cast<AWAICharacter>(Hit.GetActor());
						if (Enemy && Normals.Contains(Enemy))
						{
							FHitResult Block;
							if (!World->LineTraceSingleByChannel(Block, Center, Enemy->GetActorLocation(), ECC_Visibility) || Block.GetActor() == Enemy)
								Targets.Add(Enemy);
						}
					}
					if (Targets.Num() < 3)
						continue;
					for (int32 Direction = 0; Direction < 8; ++Direction)
					{
						Caster = Center + FRotator(0, Direction * 45, 0).Vector() * 500;
						Caster.Z = 96;
						FNavLocation Projected;
						if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)->ProjectPointToNavigation(Caster, Projected, FVector(45, 45, 150)))
							continue;
						FCollisionQueryParams Query(SCENE_QUERY_STAT(PacingCaster), false, Player);
						if (!World->OverlapBlockingTestByChannel(Caster, FQuat::Identity, ECC_Pawn,
							Player->GetCapsuleComponent()->GetCollisionShape(), Query))
						{
							Player->SetActorLocation(Caster, false, nullptr, ETeleportType::TeleportPhysics);
							if (WCombatQueries::HasClearPath(Player, Center))
								return true;
						}
					}
				}
			}
			return false;
		}

		bool FindBoltOrigin(UWorld* World, AWPlayerCharacter* Player, AWAICharacter* Enemy, FVector& Caster) const
		{
			for (int32 Direction = 0; Direction < 8; ++Direction)
			{
				Caster = Enemy->GetActorLocation() + FRotator(0, Direction * 45, 0).Vector() * 300;
				FNavLocation Projected;
				FCollisionQueryParams Query(SCENE_QUERY_STAT(PacingBoltCaster), false, Player);
				if (FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)->ProjectPointToNavigation(Caster, Projected, FVector(45, 45, 150)) &&
					!World->OverlapBlockingTestByChannel(Caster, FQuat::Identity, ECC_Pawn, Player->GetCapsuleComponent()->GetCollisionShape(), Query))
				{
					Player->SetActorLocation(Caster, false, nullptr, ETeleportType::TeleportPhysics);
					if (WCombatQueries::HasClearSkillPath(Player, Enemy->GetActorLocation(), Enemy))
						return true;
				}
			}
			return false;
		}

		FAutomationTestBase* Test;
		TArray<TWeakObjectPtr<AWAICharacter>> Normals, Optional;
		TWeakObjectPtr<AWAICharacter> Elite, BoltTarget;
		double Deadline = FPlatformTime::Seconds() + 45;
		double NextAction = 0;
		int32 Stage = 0;
		int32 ProgressBeforeBolt = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFirstMissionCombatPacingTest, "ProjectW.Mission.FirstMissionCombatPacing",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWFirstMissionCombatPacingTest::RunTest(const FString& Parameters)
{
	// 사용자 저장 데이터와 플레이 창을 공유하지 않는 명시적인 headless 검증 실행만 허용한다.
	if (!FParse::Param(FCommandLine::Get(), TEXT("CombatPacingValidation")) || !FPaths::ProjectUserDir().Contains(TEXT("CombatPacingValidation")))
	{
		AddError(TEXT("Use isolated CombatPacingValidation UserDir"));
		return false;
	}
	// 최초 에셋 검색 시간을 미션의 20초 준비 시간에 포함하지 않도록 엔진 시작 뒤 실제 맵으로 이동한다.
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game && Context.World())
		{
			UGameplayStatics::OpenLevel(Context.World(), TEXT("/Game/Level/L_FirstMission_Blockout"), true,
				TEXT("MissionId=Mission_FirstCourtyard?MissionSeed=0"));
			break;
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWFirstMissionCombatPacingFlow(this));
	return true;
}
#endif
