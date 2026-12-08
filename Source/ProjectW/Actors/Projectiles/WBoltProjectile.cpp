// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WBoltProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AWBoltProjectile::AWBoltProjectile()
{
	InitialLifeSpan = 2.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(12.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(WCollisionChannels::SkillProjectile);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Collision->SetCollisionResponseToChannel(WCollisionChannels::PlayerCharacter, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Ignore);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCollisionObjectType(WCollisionChannels::SkillProjectile);
	Mesh->SetRelativeScale3D(FVector(0.24));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->Velocity = FVector::ForwardVector;
	Movement->InitialSpeed = 1000.0f;
	Movement->bInitialVelocityInLocalSpace = true;
	Movement->ProjectileGravityScale = 0.0f;
	Movement->bRotationFollowsVelocity = true;
	Movement->OnProjectileStop.AddDynamic(this, &AWBoltProjectile::OnProjectileStopped);
}

float AWBoltProjectile::GetCollisionRadius() const
{
	return Collision->GetScaledSphereRadius();
}

void AWBoltProjectile::SetDamage(float InDamage)
{
	Damage = InDamage;
}

void AWBoltProjectile::SetImpactCue(const FDataTableRowHandle& InCue)
{
	ImpactCue = InCue;
}

void AWBoltProjectile::SetEnvironmentalImpact(const FGameplayTagContainer& InSkillTags, float InSuppressionPower,
	const FWFireIgnitionChance& InIgnitionChance)
{
	SkillTags = InSkillTags;
	SuppressionPower = InSuppressionPower;
	IgnitionChance = InIgnitionChance;
}

void AWBoltProjectile::BeginPlay()
{
	if (AActor* Caster = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(Caster, true);
		// 동행 NPC가 아군 Bolt를 막지 않도록 같은 팀 실체만 이동 질의에서 제외한다.
		const auto* Team = Caster->FindComponentByClass<UWCombatTeamComponent>();
		for (TActorIterator<APawn> It(GetWorld()); Team && It; ++It)
		{
			const auto* OtherTeam = It->FindComponentByClass<UWCombatTeamComponent>();

			if (OtherTeam && OtherTeam->TeamId == Team->TeamId)
				Collision->IgnoreActorWhenMoving(*It, true);
		}
	}

	Super::BeginPlay();
}

void AWBoltProjectile::OnProjectileStopped(const FHitResult& Hit)
{
	if (bHasImpacted)
	{
		return;
	}
	bHasImpacted = true;
	AActor* HitActor = Hit.GetActor();
	if (IsValid(HitActor) && HitActor != GetOwner())
	{
		// 오브젝트와 바닥 타일 모두 투사체가 실제로 부딪힌 몸체에서 환경 효과를 처리한다.
		if (auto* Fire = HitActor->FindComponentByClass<UWFireStateComponent>())
		{
			Fire->TryApplySkillSuppression(SkillTags, SuppressionPower);
			Fire->TryApplySkillIgnition(SkillTags, IgnitionChance);
		}
	}

	if (IsValid(HitActor) && HitActor != GetOwner() && Damage > 0.0f)
	{
		UGameplayStatics::ApplyPointDamage(
			HitActor, Damage, GetActorForwardVector(), Hit, GetInstigatorController(), this, nullptr);
	}

	if (Hit.bBlockingHit)
	{
		// 환경과 전투 판정을 마친 뒤 실제 충돌 위치에서 연출만 재생한다.
		WAbilityCue::PlayBurst(this, ImpactCue, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}

	Destroy();
}
