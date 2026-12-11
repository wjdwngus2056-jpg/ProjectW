// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Projectiles/WBoltProjectile.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/WorldObjects/WSpellVariantPickup.h"
#include "ProjectW/Actors/WorldObjects/WRescueTarget.h"
#include "ProjectW/Actors/WorldObjects/WMissionExtractionPoint.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/AbilitySystem/Combat/WAbilityHitEffect.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"

namespace
{
	/** 저장된 첫 미션의 실제 건물·충돌·적·보상·실행·종료를 한 집중 흐름에서 확인한다. */
	class FWUnifiedStatusMissionFlow : public IAutomationLatentCommand
	{
	public:
		explicit FWUnifiedStatusMissionFlow(FAutomationTestBase* InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Unified status timeout cycle=%d stage=%d"), Cycle, Stage));
				return true;
			}
			if (Now < NextAction)
				return false;
			UWorld* World = nullptr;
			for (const auto& Context : GEngine->GetWorldContexts())
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
					World = Context.World();
			auto* PC = World ? Cast<AWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Player = PC ? Cast<AWPlayerCharacter>(PC->GetPawn()) : nullptr;
			auto* Profile = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
			if (!Player || !Profile || !Profile->IsReady())
				return false;
			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			auto* Session = Player->FindComponentByClass<UWMissionVariantComponent>();
			auto Next = [&](int32 Value, double Delay = 0.1) { Stage = Value; NextAction = Now + Delay; };
			auto Reward = [&](FName Choice)
			{
				for (TActorIterator<AWSpellVariantPickup> It(World); It; ++It)
					if (It->GetOwner() == Player && !It->IsActorBeingDestroyed())
					{
						Player->SetActorLocation(It->GetActorLocation() + FVector(-90, 0, 70), false, nullptr, ETeleportType::TeleportPhysics);
						return It->TryInteract(Player) && Session->GetOpenReward() && Session->TryChoose(Session->GetOpenReward()->GetRewardId(), Choice);
					}
				return false;
			};
			auto CastAt = [&](UPrimitiveComponent* Surface)
			{
				FVector Origin;
				FHitResult Hit;
				if (!FindAim(World, Player, Surface, Origin, Hit))
					return false;
				Player->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
				UE_LOG(LogTemp, Log, TEXT("UnifiedStatus Aim cycle=%d Actor=%s Surface=%s Origin=%s"), Cycle, *GetNameSafe(Surface->GetOwner()), *Surface->GetName(), *Origin.ToString());
				FWAbilityContext Aim;
				Aim.bHasAimLocation = true;
				Aim.AimLocation = Hit.ImpactPoint;
				Aim.AimSurfaceNormal = Hit.ImpactNormal;
				Aim.AimDirection = (Hit.ImpactPoint - Origin).GetSafeNormal();
				const auto Result = Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim);
				Execution = Result.ExecutionId;
				return Result.IsAccepted();
			};

			if (Stage == 0)
			{
				auto* Station = World->GetAuthGameMode<AWFireStationGameMode>();
				if (!Station)
					return false;
				Test->TestNull(TEXT("Return clears mission overlay, preserving base loadout"), Skills->FindMissionUpgrade(TEXT("Test_Bolt")));
				if (Cycle == 2)
					return true;
				if (!Test->TestTrue(TEXT("Existing first mission selected"), Station->SelectMission(TEXT("Mission_FirstCourtyard"))) ||
					!Test->TestTrue(TEXT("Existing mission starts without a new level"), Station->TryStartSelectedMission()))
					return true;
				Next(1);
			}
			else if (Stage == 1)
			{
				const auto* State = World->GetGameState<AWMissionGameState>();
				if (!State || State->GetPhase() != EWMissionPhase::InProgress)
					return false;
				Test->TestTrue(TEXT("Restart creates a distinct attempt"), Attempt != State->GetAttemptId());
				Attempt = State->GetAttemptId();
				for (TActorIterator<AWCombatTarget> It(World); It; ++It)
				{
					It->SetAgentEnabled(false);
					It->FindComponentByClass<UWHealthComponent>()->SetDamageEnabled(true);
					if (!Enemy.IsValid() || Enemy->GetWorld() != World)
						Enemy = *It;
				}
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (auto* Emitter = It->FindComponentByClass<UWFireEmitterComponent>())
						Emitter->SetEmissionEnabled(false);
					if (auto* Status = It->FindComponentByClass<UWStatusEffectComponent>(); Status && Status->Parts.Num() >= 70)
						Building = Status;
				}
				if (!Test->TestTrue(TEXT("Actual saved modular house and mission enemy exist"), Building.IsValid() && Enemy.IsValid()))
					return true;
				Player->GetCharacterMovement()->SetComponentTickEnabled(false);
				if (!Test->TestTrue(TEXT("Real first reward selects variant"), Reward(Cycle == 0 ? TEXT("WaterBolt.Homing") : TEXT("WaterBolt.Channel"))))
					return true;
				Next(2);
			}
			else if (Stage == 2)
			{
				if (!Test->TestTrue(TEXT("Real follow-up selects cold alongside existing slow"), Reward(Cycle == 0 ? TEXT("WaterBolt.Homing.Slow") : TEXT("WaterBolt.Channel.Slow"))))
					return true;
				Part = nullptr;
				Other = nullptr;
				for (UWStatusPart* Candidate : Building->Parts)
				{
					Candidate->SetSimulationEnabled(false);
					if (!Candidate->bCombustible || !Candidate->IsExtinguished() || !Candidate->PartId.ToString().Contains(TEXT("Column")))
						continue;
					FVector Origin;
					FHitResult Hit;
					if (!Part.IsValid() && FindAim(World, Player, Candidate->GetSurfacePrimitive(), Origin, Hit))
						Part = Candidate;
					else if (!Other.IsValid())
						Other = Candidate;
				}
				if (!Test->TestTrue(TEXT("Actual independent visible fire surfaces found"), Part.IsValid() && Other.IsValid()))
					return true;
				Part->SetSimulationEnabled(true);
				Other->SetSimulationEnabled(true);
				Part->SpreadSettings.IgnitionProbability = 0;
				Other->SpreadSettings.IgnitionProbability = 0;
				Test->TestTrue(TEXT("Fire input accumulates below threshold"), Part->Accumulate(FGameplayTagContainer(WSkillElementTags::Fire), 40, Player));
				Test->TestTrue(TEXT("Below-threshold fire remains inactive"), Part->IsExtinguished());
				Part->Accumulate(FGameplayTagContainer(WSkillElementTags::Fire), 60, Player);
				Test->TestFalse(TEXT("Fire threshold activates real part"), Part->IsExtinguished());
				Test->TestTrue(TEXT("Second part burns simultaneously"), Other->TryIgnite());
				OtherIntensity = Other->GetIntensity();
				Shots = 0;
				Next(3, 0.3);
			}
			else if (Stage == 3)
			{
				if (Skills->GetCooldownRemaining(TEXT("Test_Bolt")) > 0)
					return false;
				if (!Test->TestTrue(TEXT("Actual saved Bolt/channel hits existing building surface"), CastAt(Part->GetSurfacePrimitive())))
					return true;
				++Shots;
				Next(Cycle == 0 ? 4 : 30, Cycle == 0 ? 0.55 : 0.24);
			}
			else if (Stage == 30)
			{
				Test->TestFalse(TEXT("Channel cold effect waits for actual 0.4s contact interval"), Part->IsActive(TEXT("Frost")));
				Next(4, 1.8);
			}
			else if (Stage == 4)
			{
				if (Cycle == 1)
					Skills->ReleaseAbility(TEXT("Test_Bolt"), Execution);
				Test->TestTrue(TEXT("Actual water contact applies wet without environment HP damage"), Part->IsActive(TEXT("Wet")));
				Test->TestTrue(TEXT("Separate cold payload applies surface frost"), Part->IsActive(TEXT("Frost")));
				Test->TestEqual(TEXT("Other surface remains independently burning"), Other->GetIntensity(), OtherIntensity);
				if (!Part->IsExtinguished() && Cycle == 0 && Shots < 8)
				{
					Next(3);
					return false;
				}
				Test->TestTrue(TEXT("Actual skill extinguishes selected part"), Part->IsExtinguished());
				Test->TestTrue(TEXT("Target owns five-second reignition protection"), Part->GetReignitionCooldownRemaining() > 3.5f);
				Test->TestFalse(TEXT("Protection rejects ignition from every source"), Part->TryIgniteWithProbability(1));
				Scorch = Part->GetBurnFraction();
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / FString::Printf(TEXT("Saved/UnifiedStatusSurface%d.png"), Cycle), false, false);
				for (auto* Mesh : Part->GetPresentationMeshes())
				{
					const auto& Data = Mesh->GetCustomPrimitiveData().Data;
					Test->TestTrue(TEXT("Same mesh displays persistent scorch plus wet and frost"), Data.Num() > 4 && Data[0] > 0 && Data[3] > 0 && Data[4] > 0);
				}
				Next(5, 5.1);
			}
			else if (Stage == 5)
			{
				Test->TestTrue(TEXT("Wet persists after base protection"), Part->IsActive(TEXT("Wet")));
				Test->TestFalse(TEXT("Pre-wet target resists certain ignition accumulation"), Part->TryIgniteWithProbability(1));
				Test->TestEqual(TEXT("Wet and extinguishing retain burn durability loss"), Part->GetBurnFraction(), Scorch);
				Next(6, 1.3);
			}
			else if (Stage == 6)
			{
				Test->TestFalse(TEXT("Wet naturally dries"), Part->IsActive(TEXT("Wet")));
				Test->TestTrue(TEXT("Drying restores fire eligibility"), Part->TryIgniteWithProbability(1));
				Test->TestEqual(TEXT("Reignition preserves old scorch"), Part->GetBurnFraction(), Scorch);
				if (Cycle == 0)
					CheckExistingSpread(World);
				// 실제 적을 사용하고 AI 입력만 멈춘다. CharacterMovement의 현재 속도 합성을 확인한다.
				Enemy->GetCharacterMovement()->SetComponentTickEnabled(false);
				Enemy->GetCharacterMovement()->MaxWalkSpeed = 400;
				Next(7);
			}
			else if (Stage == 7)
			{
				if (Skills->GetCooldownRemaining(TEXT("Test_Bolt")) > 0)
					return false;
				TInlineComponentArray<UPrimitiveComponent*> Primitives(Enemy.Get());
				UPrimitiveComponent* Target = nullptr;
				for (auto* Primitive : Primitives)
					if (Primitive->GetCollisionResponseToChannel(WCollisionChannels::SkillProjectile) == ECR_Block)
					{
						Target = Primitive;
						break;
					}
				if (!Test->TestTrue(TEXT("Actual skill targets existing mission monster"), Target && CastAt(Target)))
					return true;
				Next(8, Cycle == 0 ? 0.55 : 1.3);
			}
			else if (Stage == 8)
			{
				Skills->ReleaseAbility(TEXT("Test_Bolt"), Execution);
				auto* Status = Enemy->FindComponentByClass<UWStatusEffectComponent>();
				Test->TestTrue(TEXT("Separate cold effect freezes actual monster"), Status->FindPart(TEXT("Body"))->IsActive(TEXT("Frozen")));
				Test->TestEqual(TEXT("Frozen takes priority over slow in real movement"), Enemy->GetCharacterMovement()->GetMaxSpeed(), 0.0f);
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectDir() / FString::Printf(TEXT("Saved/UnifiedStatusFrozen%d.png"), Cycle), false, false);
				Enemy->GetCharacterMovement()->MaxWalkSpeed = 500;
				Next(9, 2.1);
			}
			else if (Stage == 9)
			{
				auto* Status = Enemy->FindComponentByClass<UWStatusEffectComponent>();
				Test->TestFalse(TEXT("Frozen expires"), Status->FindPart(TEXT("Body"))->IsActive(TEXT("Frozen")));
				Next(10, 1.0);
			}
			else if (Stage == 10)
			{
				Test->TestEqual(TEXT("Movement recovers using changed base speed"), Enemy->GetCharacterMovement()->GetMaxSpeed(), 500.0f);
				auto* Status = Enemy->FindComponentByClass<UWStatusEffectComponent>();
				Test->TestFalse(TEXT("Unsupported burning rejected by character target data"), Status->FindPart(TEXT("Body"))->TryIgnite());
				Status->RefreshSlow(Player, TEXT("Cleanup"), 0.3f, 10);
				if (Cycle == 0)
				{
					UGameplayStatics::ApplyDamage(Player, 100000, PC, Enemy.Get(), nullptr);
					Test->TestEqual(TEXT("Failure immediately clears target movement state"), Enemy->GetCharacterMovement()->GetMaxSpeed(), 500.0f);
					Test->TestFalse(TEXT("Failure clears wet and frost"), Part->IsActive(TEXT("Wet")) || Part->IsActive(TEXT("Frost")));
					Test->TestTrue(TEXT("Existing failure return accepted"), World->GetAuthGameMode<AWMissionGameMode>()->TryReturnToStation(PC));
					++Cycle;
					Enemy.Reset();
					Building.Reset();
					Next(0);
				}
				else
				{
					TActorIterator<AWRescueTarget> Rescue(World);
					if (!Test->TestTrue(TEXT("Existing rescue remains registered"), !!Rescue))
						return true;
					Player->SetActorLocation(Rescue->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
					Test->TestTrue(TEXT("Existing rescue interaction succeeds"), Rescue->TryInteract(Player));
					for (TActorIterator<AWCombatTarget> It(World); It; ++It)
						UGameplayStatics::ApplyDamage(*It, 100000, PC, Player, nullptr);
					Next(11);
				}
			}
			else if (Stage == 11)
			{
				TActorIterator<AWMissionExtractionPoint> Exit(World);
				const auto* State = World->GetGameState<AWMissionGameState>();
				if (!State || !State->IsExtractionAvailable() || !Exit)
					return false;
				Player->SetActorLocation(Exit->GetActorLocation() + FVector(-100, 0, 90), false, nullptr, ETeleportType::TeleportPhysics);
				Test->TestTrue(TEXT("Existing extraction accepts success"), Exit->TryInteract(Player));
				Test->TestNull(TEXT("Success clears mission spell upgrade"), Skills->FindMissionUpgrade(TEXT("Test_Bolt")));
				Test->TestFalse(TEXT("Success closes all status simulation"), Building->IsSimulationEnabled());
				++Cycle;
				Next(0);
			}
			return false;
		}

	private:
		void CheckExistingSpread(UWorld* World)
		{
			UWStatusPart* ClearSource = nullptr;
			UWStatusPart* ClearTarget = nullptr;
			UWStatusPart* CoveredSource = nullptr;
			UWStatusPart* CoveredTarget = nullptr;
			float CoveredRadius = 0;
			for (UWStatusPart* A : Building->Parts)
			{
				if (!A->bCombustible || !A->IsExtinguished() || !A->GetSurfacePrimitive())
					continue;
				for (UWStatusPart* B : Building->Parts)
				{
					if (A == B || !B->bCombustible || !B->IsExtinguished() || !B->GetSurfacePrimitive())
						continue;
					FVector Start = A->GetSurfaceBounds().GetClosestPointTo(B->GetSurfaceBounds().GetCenter());
					FVector End = B->GetSurfaceBounds().GetClosestPointTo(Start);
					A->GetSurfacePrimitive()->GetClosestPointOnCollision(End, Start);
					B->GetSurfacePrimitive()->GetClosestPointOnCollision(Start, End);
					const float Distance = FVector::Distance(Start, End);
					FCollisionQueryParams Query(SCENE_QUERY_STAT(UnifiedStatusWall), false);
					Query.AddIgnoredComponent(A->GetSurfacePrimitive());
					Query.AddIgnoredComponent(B->GetSurfacePrimitive());
					FHitResult Block;
					const bool bBlocked = !Start.Equals(End, 0.1) && World->LineTraceSingleByChannel(Block, Start, End, ECC_Visibility, Query);
					if (!ClearSource && !bBlocked && Distance <= 160)
					{
						ClearSource = A;
						ClearTarget = B;
					}
					const auto* Wall = bBlocked ? UWStatusPart::FindForSurface(Block.GetComponent()) : nullptr;
					if (!CoveredSource && Wall && Block.GetActor() == Building->GetOwner() && !Wall->bCombustible && Distance < 1000 && A != ClearSource && B != ClearTarget && A != ClearTarget && B != ClearSource)
					{
						CoveredSource = A;
						CoveredTarget = B;
						CoveredRadius = Distance + 1;
					}
				}
			}
			if (Test->TestTrue(TEXT("Existing building contains adjacent unobstructed fire parts"), ClearSource && ClearTarget))
			{
				ClearSource->SetSimulationEnabled(true);
				ClearTarget->SetSimulationEnabled(true);
				ClearSource->SpreadSettings.IgnitionProbability = 0;
				ClearTarget->SpreadSettings.IgnitionProbability = 0;
				Test->TestTrue(TEXT("Adjacent source ignites"), ClearSource->TryIgnite());
				ClearTarget->TryApplySkillSuppression(FGameplayTagContainer(WSkillElementTags::Water), 25);
				FWFireSpreadSettings Spread;
				Spread.Radius = 160;
				Spread.Interval = 0.1f;
				Spread.IgnitionProbability = 1;
				float Elapsed = 0;
				WFirePropagation::TickSpread(Building->GetOwner(), 0.1f, Elapsed, Spread, 0, ClearSource);
				Test->TestTrue(TEXT("Pre-wet actual neighboring part resists spread"), ClearTarget->IsExtinguished());
				ClearTarget->Advance(6.1f);
				WFirePropagation::TickSpread(Building->GetOwner(), 0.1f, Elapsed, Spread, 0, ClearSource);
				Test->TestFalse(TEXT("Dry neighboring part receives actual same-Actor spread"), ClearTarget->IsExtinguished());
				// 남은 내구도/완전연소의 같은 처리기를 실제 기존 부위에서 확인한다.
				ClearTarget->Advance(ClearTarget->MaximumBurnResistance + 1);
				Test->TestTrue(TEXT("Burnout becomes permanent"), ClearTarget->IsBurnedOut() && !ClearTarget->TryIgnite());
				Test->TestTrue(TEXT("Building keeps walking geometry after burnout"), ClearTarget->GetSurfacePrimitive()->IsCollisionEnabled());
				ClearSource->SetSimulationEnabled(false);
				ClearTarget->SetSimulationEnabled(false);
			}
			if (Test->TestTrue(TEXT("Existing building contains a noncombustible wall between parts"), CoveredSource && CoveredTarget))
			{
				CoveredSource->SetSimulationEnabled(true);
				CoveredTarget->SetSimulationEnabled(true);
				CoveredSource->TryIgnite();
				FWFireSpreadSettings Spread;
				Spread.Radius = CoveredRadius;
				Spread.Interval = 0.1f;
				Spread.IgnitionProbability = 1;
				float Elapsed = 0;
				WFirePropagation::TickSpread(Building->GetOwner(), 0.1f, Elapsed, Spread, 0, CoveredSource);
				Test->TestTrue(TEXT("Actual noncombustible wall blocks same-Actor spread"), CoveredTarget->IsExtinguished());
				CoveredSource->SetSimulationEnabled(false);
				CoveredTarget->SetSimulationEnabled(false);
			}
		}

		bool FindAim(UWorld* World, AActor* Player, UPrimitiveComponent* Surface, FVector& Origin, FHitResult& Hit)
		{
			if (!Surface)
				return false;
			const FVector Center = Surface->Bounds.Origin;
			for (int32 Angle = 0; Angle < 24; ++Angle)
			{
				const float Radians = Angle * PI / 12;
				Origin = Center + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0) * (Surface->Bounds.BoxExtent.Size2D() + 180);
				FCollisionQueryParams Query(SCENE_QUERY_STAT(UnifiedStatusAim), false, Player);
				if (!World->LineTraceSingleByChannel(Hit, Origin, Center, WCollisionChannels::SkillProjectile, Query,
					FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) || Hit.GetComponent() != Surface)
					continue;
				if (Cycle == 0)
				{
					const auto* ProjectileClass = LoadClass<AWBoltProjectile>(nullptr, TEXT("/Game/Actors/Projectile/BP_Test_Bolt.BP_Test_Bolt_C"));
					const float Radius = ProjectileClass ? ProjectileClass->GetDefaultObject<AWBoltProjectile>()->GetCollisionRadius() : 12;
					FHitResult Sweep;
					if (!World->SweepSingleByChannel(Sweep, Origin, Center, FQuat::Identity, WCollisionChannels::SkillProjectile,
						FCollisionShape::MakeSphere(Radius), Query, FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) ||
						Sweep.GetComponent() != Surface || Sweep.bStartPenetrating)
						continue;
					if (!Surface->GetOwner()->IsA<APawn>())
					{
						// 적이 없는 전방을 골라 저장 유도 규칙이 표면 조준을 실제로 유지하게 한다.
						const auto* Table = GetDefault<UWSpellVariantSettings>()->DefinitionTable.LoadSynchronous();
						const auto* Row = Table ? Table->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Homing"), TEXT("StatusAim")) : nullptr;
						const FWBoltHomingSettings Settings = Row ? Row->Homing : FWBoltHomingSettings();
						const FVector Forward = (Center - Origin).GetSafeNormal2D();
						bool bWouldAcquire = false;
						for (TActorIterator<APawn> It(World); It; ++It)
						{
							const FVector Offset = It->GetActorLocation() - Origin;
							if (!WCombatQueries::IsLivingHostile(Player, *It) || Offset.SizeSquared() > FMath::Square(Settings.AcquisitionRange) ||
								FVector::DotProduct(Forward, Offset.GetSafeNormal2D()) < FMath::Cos(FMath::DegreesToRadians(Settings.HalfAngleDegrees)))
								continue;
							FHitResult Block;
							bWouldAcquire |= !World->LineTraceSingleByChannel(Block, Origin, It->GetActorLocation(), WCollisionChannels::SkillProjectile,
								Query, FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) || Block.GetActor() == *It;
						}
						if (bWouldAcquire)
							continue;
					}
				}
				return true;
			}
			return false;
		}

		FAutomationTestBase* Test;
		int32 Stage = 0, Cycle = 0, Shots = 0;
		double NextAction = 0, Deadline = FPlatformTime::Seconds() + 240;
		FGuid Attempt;
		uint64 Execution = 0;
		float OtherIntensity = 0, Scorch = 0;
		TWeakObjectPtr<UWStatusEffectComponent> Building;
		TWeakObjectPtr<UWStatusPart> Part, Other;
		TWeakObjectPtr<AWCombatTarget> Enemy;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWUnifiedStatusMissionTest, "ProjectW.Status.ExistingFirstMission",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWUnifiedStatusMissionTest::RunTest(const FString& Parameters)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("UnifiedStatusValidation")) || !FPaths::ProjectUserDir().Contains(TEXT("UnifiedStatusValidation")))
	{
		AddError(TEXT("Use isolated UnifiedStatusValidation UserDir"));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWUnifiedStatusMissionFlow(this));
	return true;
}
#endif
