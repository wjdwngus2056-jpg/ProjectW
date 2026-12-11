// Copyright (C) 2026 TeamW. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WFirePresentationComponent.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/AbilitySystem/Skill/WAbility_Bolt.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/AbilitySystem/Variants/WSpellUpgradeDefinition.h"
#include "ProjectW/AbilitySystem/Combat/WAbilityHitEffect.h"
#include "ProjectW/AbilitySystem/Tests/WSkillTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWFireSurfaceTest, "ProjectW.Fire.SurfaceParts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWFireSurfaceTest::RunTest(const FString& Parameters)
{
	FWSkillTestWorld TestWorld;
	UWorld* World = TestWorld.World;
	AActor* Building = World->SpawnActor<AActor>();
	auto* Root = NewObject<USceneComponent>(Building);
	Building->SetRootComponent(Root);
	Root->RegisterComponent();
	auto AddMesh = [Building, Root](FName Name, FVector Position, FVector Scale)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Building, Name);
		Building->AddInstanceComponent(Mesh);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetupAttachment(Root);
		Mesh->SetRelativeLocation(Position);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Mesh->RegisterComponent();
		return Mesh;
	};
	auto* PartA = AddMesh(TEXT("PostA"), FVector(250, -120, 100), FVector(0.5, 0.5, 1));
	auto* PartB = AddMesh(TEXT("PostB"), FVector(250, 120, 100), FVector(0.5, 0.5, 1));
	auto* Wall = AddMesh(TEXT("NonCombustibleWall"), FVector(250, 0, 100), FVector(2, 0.2, 2));
	auto AddState = [Building](UStaticMeshComponent* Mesh)
	{
		auto* State = NewObject<UWFireStateComponent>(Building);
		Building->AddInstanceComponent(State);
		State->SurfaceComponent.OverrideComponent = Mesh;
		// 자동 확률 확산은 끄고 아래의 동일 공용 확산 함수에 확정 확률을 전달한다.
		State->SpreadSettings.IgnitionProbability = 0;
		State->RegisterComponent();
		auto* Presentation = NewObject<UWFirePresentationComponent>(Building);
		Building->AddInstanceComponent(Presentation);
		Presentation->StateComponent.OverrideComponent = State;
		Presentation->RegisterComponent();
		return State;
	};
	auto* A = AddState(PartA);
	auto* B = AddState(PartB);
	TestEqual(TEXT("Surface A selects its own state"), UWFireStateComponent::FindForSurface(PartA), A);
	TestEqual(TEXT("Surface B selects its own state"), UWFireStateComponent::FindForSurface(PartB), B);
	TestNull(TEXT("Wall does not inherit building fire"), UWFireStateComponent::FindForSurface(Wall));
	TestTrue(TEXT("A ignites independently"), A->TryIgnite());
	TestWorld.Advance(0.25f);
	TestTrue(TEXT("A accumulates scorch"), A->GetBurnFraction() > 0);
	TestEqual(TEXT("B remains unburned"), B->GetBurnFraction(), 0.0f);
	TestTrue(TEXT("A mesh receives scorch CPD"), PartA->GetCustomPrimitiveData().Data[0] > 0);
	TestEqual(TEXT("B mesh has independent zero scorch"), PartB->GetCustomPrimitiveData().Data[0], 0.0f);
	TestTrue(TEXT("B can ignite separately"), B->TryIgnite());

	// 실제 볼트 비행·첫 충돌이 Actor의 첫 상태 대신 맞은 부위만 진압하는지 확인한다.
	UClass* WaterBolt = LoadClass<UWAbility_Bolt>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
	if (!TestNotNull(TEXT("Use the actual Water-tagged bolt definition"), WaterBolt))
		return false;
	auto* Skills = TestWorld.AddSkills(WaterBolt);
	TestTrue(TEXT("Water bolt launched at A"), Skills->TryActivateSlot(EWAbilitySlot::BasicAttack,
		(PartA->GetComponentLocation() - Skills->GetOwner()->GetActorLocation()).GetSafeNormal()).IsAccepted());
	TestWorld.Advance(0.4f);
	TestTrue(TEXT("Actual impact suppresses A"), A->GetIntensity() < A->MaximumIntensity);
	TestEqual(TEXT("Same actor's B is not suppressed"), B->GetIntensity(), B->MaximumIntensity);
	FGameplayTagContainer Water;
	Water.AddTag(WSkillElementTags::Water);
	B->TryApplySkillSuppression(Water, 1000);
	TestTrue(TEXT("B extinguishes"), B->IsExtinguished());
	TestTrue(TEXT("B owns reignition cooldown"), B->GetReignitionCooldownRemaining() > 4.9f);
	TestFalse(TEXT("Immediate reignition rejected"), B->TryIgniteWithProbability(1));
	const float ScorchB = B->GetBurnFraction();
	TestWorld.Advance(5.1f);
	TestEqual(TEXT("Extinguishing preserves accumulated damage"), B->GetBurnFraction(), ScorchB);

	FWFireSpreadSettings Spread;
	Spread.Radius = 300;
	Spread.Interval = 1;
	Spread.IgnitionProbability = 1;
	float Elapsed = 0;
	WFirePropagation::TickSpread(Building, 1, Elapsed, Spread, 0, A);
	TestTrue(TEXT("Same building wall blocks spread"), B->IsExtinguished());
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WFirePropagation::TickSpread(Building, 1, Elapsed, Spread, 0, A);
	TestFalse(TEXT("Spread reaches another surface on same actor"), B->IsExtinguished());
	TestEqual(TEXT("Reignition keeps B damage"), B->GetBurnFraction(), ScorchB);
	const float ScorchA = A->GetBurnFraction();
	A->SetSimulationEnabled(false);
	B->SetSimulationEnabled(false);
	TestWorld.Advance(0.3f);
	TestEqual(TEXT("Paused surface stops burning"), A->GetBurnFraction(), ScorchA);
	TestTrue(TEXT("Building geometry remains after scorch"), PartA->IsCollisionEnabled() && PartB->IsCollisionEnabled());
	return true;
}

/** 범위 강화의 환경 명중/부위/가림 경계만 실제 공용 실행으로 확인한다. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWVariantAreaSuppressionTest, "ProjectW.Fire.VariantAreaSuppression",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWVariantAreaSuppressionTest::RunTest(const FString& Parameters)
{
	const auto* Settings = GetDefault<UWSpellVariantSettings>();
	const auto* Variants = Settings->DefinitionTable.LoadSynchronous();
	const auto* Upgrades = Settings->UpgradeTable.LoadSynchronous();
	UClass* BoltClass = LoadClass<UWAbility>(nullptr, TEXT("/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C"));
	if (!TestNotNull(TEXT("Saved variants"), Variants) || !TestNotNull(TEXT("Saved upgrades"), Upgrades) || !BoltClass)
		return false;
	for (bool bChannel : { false, true })
	{
		FWSkillTestWorld Scene;
		auto* Skills = Scene.AddSkills(BoltClass);
		auto* Building = Scene.World->SpawnActor<AActor>();
		auto* Root = NewObject<USceneComponent>(Building);
		Building->SetRootComponent(Root);
		Root->RegisterComponent();
		auto AddPart = [&](FName Id, FVector Position, FVector Scale, bool bBurning = true)
		{
			auto* Mesh = NewObject<UStaticMeshComponent>(Building, Id);
			Building->AddInstanceComponent(Mesh);
			Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Mesh->SetupAttachment(Root);
			Mesh->SetRelativeLocation(Position);
			Mesh->SetRelativeScale3D(Scale);
			Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			Mesh->RegisterComponent();
			if (bBurning)
			{
				auto* Fire = NewObject<UWFireStateComponent>(Building);
				Building->AddInstanceComponent(Fire);
				Fire->SurfaceComponent.OverrideComponent = Mesh;
				Fire->SpreadSettings.IgnitionProbability = 0;
				Fire->RegisterComponent();
				Fire->TryIgnite();
			}
			return Mesh;
		};
		auto* Direct = AddPart(TEXT("Direct"), FVector(300, 0, 100), FVector(0.4, 0.4, 1.2));
		auto* Near = AddPart(TEXT("Near"), FVector(300, 130, 100), FVector(0.4, 0.4, 1.2));
		auto* Behind = AddPart(TEXT("Behind"), FVector(300, -130, 100), FVector(0.4, 0.4, 1.2));
		auto* Outside = AddPart(TEXT("Outside"), FVector(300, 400, 100), FVector(0.4, 0.4, 1.2));
		auto* Long = AddPart(TEXT("Long"), FVector(700, 0, 250), FVector(9, 0.4, 0.4));
		AddPart(TEXT("Wall"), FVector(300, -65, 100), FVector(1.6, 0.2, 2), false);
		auto State = [](UPrimitiveComponent* Mesh) { return UWFireStateComponent::FindForSurface(Mesh); };
		const FName VariantId(bChannel ? TEXT("WaterBolt.Channel") : TEXT("WaterBolt.Homing"));
		const FName UpgradeId(bChannel ? TEXT("WaterBolt.Channel.Splash") : TEXT("WaterBolt.Homing.Splash"));
		const auto* Variant = Variants->FindRow<FWSpellVariantDefinition>(VariantId, TEXT("AreaSuppression"));
		const auto* Upgrade = Upgrades->FindRow<FWSpellUpgradeDefinition>(UpgradeId, TEXT("AreaSuppression"));
		if (!TestTrue(TEXT("Actual variant selected"), Skills->ApplyMissionVariant(*Variant, VariantId)) ||
			!TestTrue(TEXT("Actual area upgrade acquired"), Skills->ApplyMissionUpgrade(UpgradeId, *Upgrade)))
			return false;
		FWAbilityContext Aim;
		Aim.AimDirection = FVector::ForwardVector;
		Aim.bHasAimLocation = true;
		Aim.AimLocation = Direct->GetComponentLocation();
		const auto Execution = Skills->TryActivateAbility(TEXT("Test_Bolt"), Aim);
		TestTrue(TEXT("Environment-only aim accepted"), Execution.IsAccepted());
		if (bChannel)
		{
			Scene.Advance(0.24f);
			TestEqual(TEXT("Area suppression waits for configured channel interval"), State(Near)->GetIntensity(), 100.0f);
			Scene.Advance(0.4f);
			Skills->ReleaseAbility(TEXT("Test_Bolt"), Execution.ExecutionId);
		}
		else
			Scene.Advance(0.6f);
		const float NearAmount = 100 - State(Near)->GetIntensity();
		TestTrue(TEXT("Actual impact suppresses another part on the same actor"), bChannel ? NearAmount >= 22 && NearAmount <= 30 : FMath::IsNearlyEqual(NearAmount, 25.0f));
		TestTrue(TEXT("Direct part is not suppressed twice by the area"), bChannel ? State(Direct)->GetIntensity() > 58 && State(Direct)->GetIntensity() < 65 : FMath::IsNearlyEqual(State(Direct)->GetIntensity(), 75.0f));
		TestEqual(TEXT("Same actor noncombustible wall blocks suppression"), State(Behind)->GetIntensity(), 100.0f);
		TestEqual(TEXT("Outside surface is unchanged"), State(Outside)->GetIntensity(), 100.0f);
		TestTrue(TEXT("Long surface uses nearest collision point rather than actor or mesh center"), State(Long)->GetIntensity() < 100);

		FHitResult Impact(Building, Direct, FVector(280, 0, 100), FVector(-1, 0, 0));
		Impact.bBlockingHit = true;
		WAbilityHitEffects::FImpactContext Context;
		Context.Suppression = 25;
		auto Effect = Upgrade->HitEffects[0];
		const float Before = State(Near)->GetIntensity();
		WAbilityHitEffects::Apply(Skills->GetOwner(), Impact, Effect, Context);
		TestEqual(TEXT("Missing water tag cannot suppress"), State(Near)->GetIntensity(), Before);
		Context.SkillTags.AddTag(WSkillElementTags::Water);
		Effect.SuppressionScale = 0;
		WAbilityHitEffects::Apply(Skills->GetOwner(), Impact, Effect, Context);
		TestEqual(TEXT("Data can disable area suppression"), State(Near)->GetIntensity(), Before);
		Effect.SuppressionScale = 1;
		State(Near)->SetSimulationEnabled(false);
		WAbilityHitEffects::Apply(Skills->GetOwner(), Impact, Effect, Context);
		TestEqual(TEXT("Mission-stopped fire cannot receive suppression"), State(Near)->GetIntensity(), Before);
	}
	return true;
}

#endif
