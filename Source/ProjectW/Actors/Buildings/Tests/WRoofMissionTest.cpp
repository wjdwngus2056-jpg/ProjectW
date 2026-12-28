// Copyright (C) 2026 TeamW. All Rights Reserved.
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "ProjectW/Actors/Buildings/WRoofOcclusionSubsystem.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Core/Framework/WLocalPlayerViewSubsystem.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/Mission/Placement/WFirstMissionLayoutRules.h"

namespace
{
	/** 기존 지형과 카메라에서 조준한 좌표로 실제 기본형과 채널 변주를 시전한다. */
	class FWRoofMissionFlow : public IAutomationLatentCommand
	{
		struct FCircleSite
		{
			FString Name;
			FVector Position;
			TArray<TWeakObjectPtr<UStaticMeshComponent>> Surfaces;
		};

	public:
		explicit FWRoofMissionFlow(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Roof mission timed out at stage %d"), Stage));
				return true;
			}

			UWorld* World = GEngine->GetCurrentPlayWorld();
			auto* PC = World ? Cast<AWPlayerController>(World->GetFirstPlayerController()) : nullptr;
			auto* Player = PC ? Cast<AWPlayerCharacter>(PC->GetPawn()) : nullptr;
			const auto* Mission = World ? World->GetGameState<AWMissionGameState>() : nullptr;
			if (!Player || !Mission || Mission->GetPhase() != EWMissionPhase::InProgress || World->GetTimeSeconds() < NextAction)
			{
				return false;
			}

			auto* Skills = Player->FindComponentByClass<UWSkillComponent>();
			const auto Next = [&](double Delay) { ++Stage; NextAction = World->GetTimeSeconds() + Delay; };
			if (Stage == 0)
			{
				for (TActorIterator<AActor> It(World); It; ++It)
				{
					if (auto* Enemy = Cast<AWCombatTarget>(*It))
					{
						Enemy->SetAgentEnabled(false);
					}
					if (auto* Rules = Cast<AWFirstMissionLayoutRules>(*It))
					{
						Layout = Rules;
					}
					if (It->GetClass()->GetFName() == TEXT("BP_FM_CourtyardHouse_C"))
					{
						MainHouse = *It;
						AddBuildingSite(**It, TEXT("Main"), FVector(-470, 175, 163));
					}
					else if (It->GetClass()->GetFName() == TEXT("BP_FM_PorchStore_C"))
					{
						AddBuildingSite(**It, TEXT("Store"), FVector(0, 38, 163));
					}
					else if (It->GetClass()->GetFName() == TEXT("BP_FM_CompactWarehouse_C"))
					{
						AddBuildingSite(**It, TEXT("Warehouse"), FVector(0, 0, 163));
					}
					if (auto* Emitter = It->FindComponentByClass<UWFireEmitterComponent>())
					{
						Emitter->SetEmissionEnabled(false);
					}
					if (auto* Status = It->FindComponentByClass<UWStatusEffectComponent>())
					{
						for (UWStatusPart* Part : Status->Parts)
						{
							Part->SpreadSettings.IgnitionProbability = 0;
						}
					}
				}
				if (!Test.TestNotNull(TEXT("Existing main house"), MainHouse.Get()) ||
					!Test.TestNotNull(TEXT("Existing layout rules"), Layout.Get()))
				{
					return true;
				}
				TInlineComponentArray<UStaticMeshComponent*> HouseMeshes(MainHouse.Get());
				for (auto* Mesh : HouseMeshes)
				{
					const FString Name = Mesh->GetName();
					if (Name.StartsWith(TEXT("Main_")) && (Name.Contains(TEXT("Roof")) || Name.Contains(TEXT("Ceiling")) || Name.Contains(TEXT("Gable"))))
					{
						Test.TestFalse(TEXT("Main roof needs no group tag"), Mesh->ComponentHasTag(TEXT("Roof.Main")));
						MainRoofs.Add(Mesh);
					}
				}
				TInlineComponentArray<UStaticMeshComponent*> GateMeshes(Layout.Get());
				Arrival = Player->GetActorLocation();
				UStaticMeshComponent* Wall = nullptr;
				for (auto* Mesh : GateMeshes)
				{
					if (!Mesh->GetStaticMesh())
					{
						continue;
					}
					const FString MeshName = Mesh->GetStaticMesh()->GetName();
					const double FromOuterGate = FVector::DistSquared2D(Mesh->Bounds.Origin, Layout->GetOuterGateCenter());
					if (MeshName.EndsWith(TEXT("GT_RoofBay")))
					{
						if (FromOuterGate < FMath::Square(250.0))
						{
							OuterRoof = Mesh;
							GateRoofs.Add(Mesh);
						}
						else
						{
							FVector Position = Mesh->Bounds.Origin;
							Position.Z = Layout->GetOuterGateCenter().Z + 155;
							Sites.Add({TEXT("InnerGate"), Position, {Mesh}});
						}
					}
					else if (MeshName.EndsWith(TEXT("StraightWall")) && (!Wall ||
						FromOuterGate < FVector::DistSquared2D(Wall->Bounds.Origin, Layout->GetOuterGateCenter())))
					{
						Wall = Mesh;
					}
				}
				if (Wall)
				{
					const FVector Normal = Wall->GetRightVector().GetSafeNormal2D();
					const double Side = FMath::Sign(FVector::DotProduct(PC->PlayerCameraManager->GetCameraRotation().Vector(), Normal));
					FVector Position = Wall->Bounds.Origin + Normal * (Side * 100);
					Position.Z = Arrival.Z;
					Sites.Add({TEXT("PerimeterWall"), Position, {Wall}});
				}
				if (!Test.TestTrue(TEXT("Actual main roof components"), !MainRoofs.IsEmpty()) ||
					!Test.TestNotNull(TEXT("Generated outer gate roof"), OuterRoof.Get()) ||
					!Test.TestEqual(TEXT("Expanded house, store, warehouse, inner gate and perimeter wall available"), Sites.Num(), 5))
				{
					return true;
				}

				Player->GetCharacterMovement()->SetComponentTickEnabled(false);
				// 새로 추가된 뒤쪽 마루에서 카메라와 술법을 검증한다.
				const auto* Status = MainHouse->FindComponentByClass<UWStatusEffectComponent>();
				const auto* Fire = Status ? Status->FindPart(TEXT("Main_Column_InteriorFire")) : nullptr;
				Test.TestTrue(TEXT("Indoor post starts burning and resolves its own surface"),
					Fire && !Fire->IsExtinguished() && Fire->GetSurfacePrimitive());
				const FVector Position = MainHouse->GetActorTransform().TransformPosition(FVector(0, 135, 163));
				Player->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
				Next(0.6);
			}
			else if (Stage == 1 || Stage == 3 || Stage == 5)
			{
				const FName Id = Stage == 3 ? FName(TEXT("PrototypeAreaPulse")) : FName(TEXT("Test_Bolt"));
				if (Stage == 1)
				{
					// 원 안에서 기와가 옅어져도 위쪽 지붕·천장은 실제 술법을 막는다.
					FHitResult RoofBlock;
					World->LineTraceSingleByChannel(RoofBlock, Player->GetActorLocation(), Player->GetActorLocation() + FVector(0, 0, 650),
						WCollisionChannels::SkillProjectile, FCollisionQueryParams(SCENE_QUERY_STAT(RoofTest), false, Player),
						FCollisionResponseParams(WCollisionChannels::SkillHitResponses()));
					const auto* Roof = Cast<UStaticMeshComponent>(RoofBlock.GetComponent());
					Test.TestTrue(TEXT("Masked ceiling still blocks the physical spell channel"),
						Roof && MainRoofs.Contains(Roof));
					const bool bActiveRoof = MainRoofs.ContainsByPredicate([](const auto& Part)
					{
						return Part.IsValid() && CheckCircle(*Part, false);
					});
					Test.TestTrue(TEXT("Main house retains a non-colliding film"), bActiveRoof);
					Test.TestTrue(TEXT("Main roof remains aimable outside the circle"), CanAimOutsideCircle(*PC, *Player));
					Test.TestFalse(TEXT("Opening the circle does not add a light to the indoor character"), IsCircleFillVisible(*Player));
				}
				if (Stage == 3)
				{
					TInlineComponentArray<UStaticMeshComponent*> Walls(MainHouse.Get());
					for (const UStaticMeshComponent* Wall : Walls)
					{
						if (Wall->GetFName() == TEXT("Main_RearWall_1"))
						{
							FWAbilityContext BehindWall;
							BehindWall.bHasAimLocation = true;
							BehindWall.AimDirection = (Wall->Bounds.Origin - Player->GetActorLocation()).GetSafeNormal2D();
							BehindWall.AimLocation = Wall->Bounds.Origin + BehindWall.AimDirection * 60;
							BehindWall.AimLocation.Z = Player->GetActorLocation().Z;
							Test.TestEqual(TEXT("Area skill keeps its physical wall cover check"),
								Skills->TryActivateAbility(Id, BehindWall).Status, EWAbilityRequestStatus::CustomConditionFailed);
							break;
						}
					}
				}
				if (Stage == 5)
				{
					const auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/AbilitySystem/Variants/DT_SpellVariants.DT_SpellVariants"));
					const auto* Row = Table ? Table->FindRow<FWSpellVariantDefinition>(TEXT("WaterBolt.Channel"), TEXT("RoofMission")) : nullptr;
					if (!Test.TestTrue(TEXT("Actual channel variant applied"), Row && Skills->ApplyMissionVariant(*Row, TEXT("WaterBolt.Channel"))))
					{
						return true;
					}
				}
				FWAbilityContext Aim;
				Target = FindInteriorTarget(*PC, *Player, Aim);
				if (!Test.TestNotNull(TEXT("Actual camera ray selects room floor through cut geometry"), Target.Get()) ||
					!Test.TestTrue(TEXT("Selected mission floor is burning"), !Target->IsExtinguished() || Target->TryIgnite()))
				{
					return true;
				}
				Before = Target->GetIntensity();
				const auto Result = Skills->TryActivateAbility(Id, Aim);
				Execution = Result.ExecutionId;
				if (!Test.TestTrue(*FString::Printf(TEXT("Spell accepts indoor surface (%s)"), *Id.ToString()), Result.IsAccepted()))
				{
					return true;
				}
				if (Stage == 1 && !FParse::Param(FCommandLine::Get(), TEXT("NullRHI")))
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("RoofCircleInterior.png"), false, false);
				}
				Next(Stage == 5 ? 1.3 : 0.6);
			}
			else if (Stage == 2 || Stage == 4 || Stage == 6)
			{
				Test.TestTrue(TEXT("Real impact reduces fire intensity on selected floor"), Target.IsValid() && Target->GetIntensity() < Before);
				UE_LOG(LogTemp, Display, TEXT("Roof test stage=%d floor=%s intensity %.1f -> %.1f"), Stage,
					*GetNameSafe(Target.Get()), Before, Target.IsValid() ? Target->GetIntensity() : -1);
				if (Stage == 6)
				{
					Skills->ReleaseAbility(TEXT("Test_Bolt"), Execution);
					Skills->ClearMissionVariants();
					FVector Outside = Layout->GetOuterGateCenter() - Layout->GetOuterGateInward() * 500;
					Outside.Z = Arrival.Z;
					Player->SetActorLocation(Outside, false, nullptr, ETeleportType::TeleportPhysics);
					Next(FMath::Max(0.7, Skills->GetCooldownRemaining(TEXT("Test_Bolt")) + 0.1));
					return false;
				}
				// 앞 단계에서 완전히 꺼졌다면 재발화 대기가 지난 같은 실내 부재를 다시 쓸 수 있다.
				Next(Stage == 4 ? 5.5 : 0.7);
			}
			else if (Stage == 7)
			{
				for (const auto& Roof : MainRoofs)
				{
					Test.TestTrue(TEXT("Cut is reset on leaving the house"), Roof.IsValid() && !IsCut(*Roof));
				}
				FWAbilityContext Aim;
				Target = FindExteriorTarget(*PC, *Player, Aim);
				if (!Test.TestNotNull(TEXT("Visible exterior gate roof remains aimable"), Target.Get()) ||
					!Test.TestTrue(TEXT("Gate roof is burning"), !Target->IsExtinguished() || Target->TryIgnite()))
				{
					return true;
				}
				Before = Target->GetIntensity();
				if (!Test.TestTrue(TEXT("Base bolt accepts exterior roof"), Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim).IsAccepted()))
				{
					return true;
				}
				if (!FParse::Param(FCommandLine::Get(), TEXT("NullRHI")))
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("RoofCircleExterior.png"), false, false);
				}
				// 관문까지 비행하는 탄과 다음 프레임의 실제 명중 콜백을 기다린다.
				Next(1.2);
			}
			else if (Stage == 8)
			{
				Test.TestTrue(TEXT("Actual bolt suppresses the visible roof"), Target.IsValid() && Target->GetIntensity() < Before);
				UE_LOG(LogTemp, Display, TEXT("Roof test exterior intensity %.1f -> %.1f"), Before, Target.IsValid() ? Target->GetIntensity() : -1);
				GateViewPosition = Layout->GetOuterGateCenter() + FVector(0, 0, 155);
				Player->SetActorLocation(GateViewPosition, false, nullptr, ETeleportType::TeleportPhysics);
				Next(0.35);
			}
			else if (Stage == 9)
			{
				Test.TestTrue(TEXT("Generated outer gate and fire share the radial state"), OuterRoof.IsValid() && CheckCircle(*OuterRoof, true));
				Test.TestFalse(TEXT("Opening the gate circle does not add a light to the character"), IsCircleFillVisible(*Player));
				if (!FParse::Param(FCommandLine::Get(), TEXT("NullRHI")))
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("RoofCircleGate.png"), false, false);
				}
				Next(0.25);
			}
			else if (Stage == 10)
			{
				// 기존 레벨과 떨어진 임시 위치에 같은 메시를 일반 엔진 Actor로 배치한다. 패키지를 저장하지 않는다.
				const FVector Offset(0, 0, 4500);
				FTransform Transform = OuterRoof->GetComponentTransform();
				Transform.AddToTranslation(Offset);
				FActorSpawnParameters Spawn;
				Spawn.ObjectFlags |= RF_Transient;
				Spawn.bDeferConstruction = true;
				Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				PlainRoof = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Spawn);
				if (!Test.TestNotNull(TEXT("Plain engine StaticMeshActor"), PlainRoof.Get()))
				{
					return true;
				}
				auto* Mesh = PlainRoof->GetStaticMeshComponent();
				// 런타임에 테스트 메시를 지정할 때만 이동 가능 상태로 둔 뒤 엔진의 원래 설정으로 돌린다.
				const auto OriginalMobility = Mesh->Mobility;
				Mesh->SetMobility(EComponentMobility::Movable);
				const bool bAssigned = Mesh->SetStaticMesh(OuterRoof->GetStaticMesh());
				Mesh->SetMobility(OriginalMobility);
				PlainRoof->FinishSpawning(Transform);
				if (!Test.TestTrue(TEXT("Plain actor is assigned the same roof asset"), bAssigned && Mesh->GetStaticMesh()))
				{
					PlainRoof->Destroy();
					return true;
				}
				Player->SetActorLocation(GateViewPosition + Offset, false, nullptr, ETeleportType::TeleportPhysics);
				Next(0.65);
			}
			else if (Stage == 11)
			{
				const auto* Mesh = PlainRoof->GetStaticMeshComponent();
				Test.TestTrue(TEXT("Ordinary roof actor uses circular translucency without Blueprint, tags or per-actor profile"),
					Mesh->GetStaticMesh() == OuterRoof->GetStaticMesh() && Mesh->ComponentTags.IsEmpty() && PlainRoof->Tags.IsEmpty() &&
					Mesh->GetCollisionResponseToChannel(ECC_Camera) == ECR_Block && CheckCircle(*Mesh, false));
				UE_LOG(LogTemp, Display, TEXT("Roof test plain actor=%s mesh=%s circle strength=%.2f camera=%s pawn=%s surface=%s"),
					*GetNameSafe(PlainRoof.Get()), *GetNameSafe(Mesh->GetStaticMesh()), GetCircleStrength(*Mesh),
					*PC->PlayerCameraManager->GetCameraLocation().ToString(), *Player->GetActorLocation().ToString(), *Mesh->Bounds.Origin.ToString());
				Player->SetActorLocation(Arrival, false, nullptr, ETeleportType::TeleportPhysics);
				Next(0.65);
			}
			else if (Stage == 12)
			{
				Test.TestTrue(TEXT("Generated gate restores away from the gate"), OuterRoof.IsValid() && !IsCut(*OuterRoof));
				const auto* Mesh = PlainRoof->GetStaticMeshComponent();
				Test.TestTrue(TEXT("Plain actor restores its original asset material"), !IsCut(*Mesh) &&
					Mesh->GetMaterial(0) == Mesh->GetStaticMesh()->GetMaterial(0));
				PlainRoof->Destroy();
				Next(0.2);
			}
			else
			{
				const int32 Index = (Stage - 13) / 2;
				if (Index >= Sites.Num())
				{
					if ((Stage - 13) % 2 == 0)
					{
						const FVector Position = Arrival + FVector(0, 0, 5000);
						Player->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
						DepthProbe = MakeDepthProbe(*World, Position, PC->PlayerCameraManager->GetCameraRotation());
						if (Test.TestNotNull(TEXT("The same-component depth probe was created"), DepthProbe.Get()))
						{
							Next(0.65);
							return false;
						}
					}
					else if (DepthProbe.IsValid())
					{
						CheckRearAim(*PC, *Player);
						DepthProbe->Destroy();
					}
					Player->SetActorLocation(Arrival, false, nullptr, ETeleportType::TeleportPhysics);
					return true;
				}
				const FCircleSite& Site = Sites[Index];
				if ((Stage - 13) % 2 == 0)
				{
					Player->SetActorLocation(Site.Position, false, nullptr, ETeleportType::TeleportPhysics);
					Next(0.65);
					return false;
				}

				// 실제 건물마다 모델이 원형 레이어 뒤에서도 그림자를 만드는지 확인한다.
				const bool bActive = Site.Surfaces.ContainsByPredicate([](const auto& Mesh)
				{
					return Mesh.IsValid() && CheckCircle(*Mesh, false);
				});
				Test.TestTrue(*FString::Printf(TEXT("%s uses the shared circle and retains shadow casting"), *Site.Name), bActive);
				UE_LOG(LogTemp, Display, TEXT("Roof test site=%s circle=%d parts=%d"), *Site.Name, bActive, Site.Surfaces.Num());
				if (!FParse::Param(FCommandLine::Get(), TEXT("NullRHI")))
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / (TEXT("RoofCircle") + Site.Name + TEXT(".png")), false, false);
				}
				Next(0.2);
			}
			return false;
		}

	private:
		void AddBuildingSite(AActor& Building, const FString& Prefix, const FVector& LocalPosition)
		{
			FCircleSite Site{Prefix, Building.GetActorTransform().TransformPosition(LocalPosition), {}};
			TInlineComponentArray<UStaticMeshComponent*> Meshes(&Building);
			for (auto* Mesh : Meshes)
			{
				const FString Name = Mesh->GetName();
				if (Name.StartsWith(Prefix + TEXT("_")) && (Name.Contains(TEXT("Roof")) || Name.Contains(TEXT("Ceiling"))))
				{
					Site.Surfaces.Add(Mesh);
				}
			}
			Sites.Add(MoveTemp(Site));
		}

		static bool IsCircleFillVisible(const AActor& Player)
		{
			TInlineComponentArray<UPointLightComponent*> Lights(&Player);
			return Lights.ContainsByPredicate([](const UPointLightComponent* Light)
			{
				return Light->ComponentHasTag(TEXT("Roof.CircleFill")) && Light->IsVisible();
			});
		}

		static float GetCircleStrength(const UPrimitiveComponent& Primitive)
		{
			const auto& Data = Primitive.GetCustomPrimitiveData().Data;
			const int32 Index = UWRoofOcclusionSubsystem::CircleStrengthIndex;
			return Data.IsValidIndex(Index) ? Data[Index] : 0;
		}

		static bool IsCut(const UStaticMeshComponent& Mesh)
		{
			return GetCircleStrength(Mesh) > 0;
		}

		static bool CheckCircle(const UStaticMeshComponent& Roof, bool bExpectFire)
		{
			bool bFilm = false;
			bool bFire = false;
			for (const USceneComponent* Child : Roof.GetAttachChildren())
			{
				if (const auto* Film = Cast<UStaticMeshComponent>(Child))
				{
					bFilm |= Film->IsVisible() && Film->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
						!Film->CastShadow && GetCircleStrength(*Film) > 0.99f;
				}
				if (const auto* Fire = Cast<UNiagaraComponent>(Child))
				{
					bFire |= Fire->GetRenderingEnabled() && GetCircleStrength(*Fire) > 0.99f;
				}
			}
			const auto& Data = Roof.GetCustomPrimitiveData().Data;
			const int32 RadiusIndex = UWRoofOcclusionSubsystem::CircleDataIndex + 3;
			return Roof.CastShadow && Roof.bRenderInMainPass && GetCircleStrength(Roof) > 0.99f && Data.IsValidIndex(RadiusIndex) &&
				FMath::IsNearlyEqual(Data[RadiusIndex], 0.255f) && bFilm && (bFire || !bExpectFire);
		}

		static AStaticMeshActor* MakeDepthProbe(UWorld& World, const FVector& Location, const FRotator& Rotation)
		{
			const auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (!Cube)
			{
				return nullptr;
			}

			FActorSpawnParameters Spawn;
			Spawn.ObjectFlags |= RF_Transient;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			auto* Actor = World.SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Location, Rotation, Spawn);
			if (!Actor)
			{
				return nullptr;
			}

			// 같은 컴포넌트에 앞뒤 면을 두어 첫 면을 건너뛸 때 메시 전체가 제외되는 회귀를 검출한다.
			auto* Mesh = DuplicateObject<UStaticMesh>(Cube, Actor);
			auto* Collision = NewObject<UBodySetup>(Mesh);
			Collision->CollisionTraceFlag = CTF_UseSimpleAsComplex;
			for (float Depth : {-120.0f, 110.0f})
			{
				FKBoxElem& Box = Collision->AggGeom.BoxElems.Emplace_GetRef(10, 80, 80);
				Box.Center.X = Depth;
			}
			Mesh->SetBodySetup(Collision);

			auto* Component = Actor->GetStaticMeshComponent();
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetCollisionProfileName(TEXT("BlockAll"));
			Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			Component->SetCanEverAffectNavigation(false);
			Component->SetStaticMesh(Mesh);
			return Actor;
		}

		void CheckRearAim(AWPlayerController& PC, const AWPlayerCharacter& Player)
		{
			FVector2D Screen;
			FVector Start, Direction;
			if (!Test.TestTrue(TEXT("The probe projects to the center of the real camera view"),
				PC.ProjectWorldLocationToScreen(Player.GetActorLocation(), Screen) &&
				PC.DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Start, Direction)))
			{
				return;
			}

			const auto* Mesh = DepthProbe->GetStaticMeshComponent();
			const FVector End = Start + Direction * 10000;
			const FCollisionQueryParams Params(SCENE_QUERY_STAT(RoofRearAim), false, &Player);
			UWorld* World = Player.GetWorld();
			FHitResult Raw, Visible;
			World->LineTraceSingleByChannel(Raw, Start, End, ECC_Visibility, Params);
			const bool bAimHit = World->GetSubsystem<UWLocalPlayerViewSubsystem>()->TraceSurface(Player, Start, End, Visible);
			const FVector Axis = DepthProbe->GetActorForwardVector();
			const double RawDepth = FVector::DotProduct(Raw.ImpactPoint - DepthProbe->GetActorLocation(), Axis);
			const double VisibleDepth = FVector::DotProduct(Visible.ImpactPoint - DepthProbe->GetActorLocation(), Axis);
			Test.TestTrue(TEXT("The front face activates the circle and blocks the unfiltered query"),
				Raw.GetComponent() == Mesh && RawDepth < -100 && GetCircleStrength(*Mesh) > 0.99f);
			Test.TestTrue(TEXT("The filtered aim selects the visible rear face of the same active mesh"),
				bAimHit && Visible.GetComponent() == Mesh && VisibleDepth > 100);
			UE_LOG(LogTemp, Display, TEXT("Roof test same mesh front depth=%.1f, selectable rear depth=%.1f"), RawDepth, VisibleDepth);
		}

		bool CanAimOutsideCircle(AWPlayerController& PC, const AWPlayerCharacter& Player) const
		{
			UWorld* World = Player.GetWorld();
			FVector2D Center;
			int32 Width, Height;
			PC.GetViewportSize(Width, Height);
			if (!PC.ProjectWorldLocationToScreen(Player.GetActorLocation(), Center) || Height <= 0)
			{
				return false;
			}
			for (const double Radius : {0.257, 0.275, 0.29, 0.35})
			{
				for (int32 Step = 0; Step < 48; ++Step)
				{
					const double Angle = Step * UE_TWO_PI / 48;
					const FVector2D Point = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (Height * Radius);
					FVector Origin, Direction;
					FHitResult Hit;
					if (PC.DeprojectScreenPositionToWorld(Point.X, Point.Y, Origin, Direction) &&
						World->GetSubsystem<UWLocalPlayerViewSubsystem>()->TraceSurface(Player, Origin, Origin + Direction * 10000, Hit) &&
						MainRoofs.Contains(Cast<UStaticMeshComponent>(Hit.GetComponent())))
					{
						return true;
					}
				}
			}
			return false;
		}

		UWStatusPart* FindInteriorTarget(AWPlayerController& PC, AWPlayerCharacter& Player, FWAbilityContext& Aim) const
		{
			const auto* Status = MainHouse->FindComponentByClass<UWStatusEffectComponent>();
			UWorld* World = Player.GetWorld();
			// 마우스 입력에서 쓰는 공용 표면 선택기로 실제 카메라 광선을 보내고, 물리 차폐는 따로 검사한다.
			const auto* View = World->GetSubsystem<UWLocalPlayerViewSubsystem>();
			for (UWStatusPart* Part : Status->Parts)
			{
				if (!Part->PartId.ToString().StartsWith(TEXT("Main_RoomFloor_Rear")) || (Part->IsExtinguished() && !Part->CanIgnite()))
				{
					continue;
				}
				const FBox Bounds = Part->GetSurfaceBounds();
				for (double X : {-0.7, 0.0, 0.45, 0.7, 0.85})
				{
					for (double Y : {-0.85, -0.7, -0.45, 0.0, 0.7})
					{
						const FVector Point = Bounds.GetCenter() + Bounds.GetExtent() * FVector(X, Y, 1);
						FVector2D Screen;
						FVector Origin, Direction;
						if (!PC.ProjectWorldLocationToScreen(Point, Screen) || !PC.DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Direction))
						{
							continue;
						}
						FHitResult Original, Visible, Cover;
						const FVector End = Origin + Direction * 10000;
						const FCollisionQueryParams Params(SCENE_QUERY_STAT(RoofTest), false, &Player);
						World->LineTraceSingleByChannel(Original, Origin, End, ECC_Visibility, Params);
						View->TraceSurface(Player, Origin, End, Visible);
						if (!MainRoofs.Contains(Cast<UStaticMeshComponent>(Original.GetComponent())) ||
							Visible.GetComponent() != Part->GetSurfacePrimitive())
						{
							continue;
						}
						World->LineTraceSingleByChannel(Cover, Player.GetActorLocation(), Visible.ImpactPoint - FVector(0, 0, 2),
							WCollisionChannels::SkillProjectile, Params, FCollisionResponseParams(WCollisionChannels::SkillHitResponses()));
						if (Cover.GetComponent() != Part->GetSurfacePrimitive() ||
							FMath::Abs(Visible.ImpactPoint.Z - Player.GetActorLocation().Z) > 95)
						{
							continue;
						}
						Aim.bHasAimLocation = true;
						Aim.AimLocation = Visible.ImpactPoint;
						Aim.AimSurfaceNormal = Visible.ImpactNormal;
						Aim.AimDirection = (Aim.AimLocation - Player.GetActorLocation()).GetSafeNormal();
						UE_LOG(LogTemp, Display, TEXT("Roof test indoor aim %s -> %s"), *GetNameSafe(Original.GetComponent()), *GetNameSafe(Visible.GetComponent()));
						return Part;
					}
				}
			}
			return nullptr;
		}

		UWStatusPart* FindExteriorTarget(AWPlayerController& PC, AWPlayerCharacter& Player, FWAbilityContext& Aim) const
		{
			UWorld* World = Player.GetWorld();
			const auto* View = World->GetSubsystem<UWLocalPlayerViewSubsystem>();
			for (const auto& Gate : GateRoofs)
			{
				if (!Gate.IsValid() || FVector::DistSquared2D(Gate->Bounds.Origin, Layout->GetOuterGateCenter()) > FMath::Square(250.0))
				{
					continue;
				}
				const FBox Bounds = Gate->Bounds.GetBox();
				for (double X : {-0.85, -0.45, 0.0, 0.45, 0.85})
				{
					for (double Y : {-0.85, -0.45, 0.0, 0.45, 0.85})
					{
						FVector2D Screen;
						FVector Origin, Direction;
						FHitResult Hit, Cover;
						if (!PC.ProjectWorldLocationToScreen(Bounds.GetCenter() + Bounds.GetExtent() * FVector(X, Y, 0), Screen) ||
							!PC.DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Origin, Direction) ||
							!View->TraceSurface(Player, Origin, Origin + Direction * 10000, Hit) || Hit.GetComponent() != Gate.Get())
						{
							continue;
						}
						const FVector Forward = (Hit.ImpactPoint - Player.GetActorLocation()).GetSafeNormal();
						World->LineTraceSingleByChannel(Cover, Player.GetActorLocation(), Hit.ImpactPoint + Forward * 3,
							WCollisionChannels::SkillProjectile, FCollisionQueryParams(SCENE_QUERY_STAT(RoofTest), false, &Player),
							FCollisionResponseParams(WCollisionChannels::SkillHitResponses()));
						if (Cover.GetComponent() != Gate.Get())
						{
							continue;
						}
						Aim.bHasAimLocation = true;
						Aim.AimLocation = Hit.ImpactPoint;
						Aim.AimSurfaceNormal = Hit.ImpactNormal;
						Aim.AimDirection = Forward;
						return UWStatusPart::FindForSurface(Gate.Get());
					}
				}
			}
			return nullptr;
		}

		FAutomationTestBase& Test;
		TWeakObjectPtr<AActor> MainHouse;
		TWeakObjectPtr<AWFirstMissionLayoutRules> Layout;
		TWeakObjectPtr<AStaticMeshActor> PlainRoof;
		TWeakObjectPtr<AStaticMeshActor> DepthProbe;
		TWeakObjectPtr<UStaticMeshComponent> OuterRoof;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> MainRoofs;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> GateRoofs;
		TArray<FCircleSite> Sites;
		TWeakObjectPtr<UWStatusPart> Target;
		FVector Arrival = FVector::ZeroVector;
		FVector GateViewPosition = FVector::ZeroVector;
		double Deadline = FPlatformTime::Seconds() + 120;
		double NextAction = 0;
		int32 Stage = 0;
		float Before = 0;
		uint64 Execution = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWRoofMissionTest, "ProjectW.Buildings.FirstMissionRoof",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWRoofMissionTest::RunTest(const FString& Parameters)
{
	// 사용자 플레이의 저장 데이터를 변경하지 않는 검증 인스턴스만 사용한다.
	if (!FParse::Param(FCommandLine::Get(), TEXT("RoofValidation")) || !FPaths::ProjectUserDir().Contains(TEXT("RoofValidation")))
	{
		AddError(TEXT("Use isolated RoofValidation UserDir"));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWRoofMissionFlow(*this));
	return true;
}
#endif
