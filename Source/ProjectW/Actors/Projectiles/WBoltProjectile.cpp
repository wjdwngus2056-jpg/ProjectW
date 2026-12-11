// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WBoltProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "UObject/ConstructorHelpers.h"

AWBoltProjectile::AWBoltProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	InitialLifeSpan = 2.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(12.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(WCollisionChannels::SkillProjectile);
	Collision->SetCollisionResponseToChannels(WCollisionChannels::SkillHitResponses());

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

void AWBoltProjectile::SetHomingTarget(AActor* Target, float Acceleration)
{
	// 설정과 대상은 이 탄의 스냅샷이다. 없는 대상은 엔진 기본 직진 동작을 유지한다.
	Movement->HomingTargetComponent = IsValid(Target) ? Target->GetRootComponent() : nullptr;
	Movement->bIsHomingProjectile = Movement->HomingTargetComponent.IsValid();
	Movement->HomingAccelerationMagnitude = Acceleration;
	if (Movement->bIsHomingProjectile)
	{
		if (Movement->MaxSpeed <= 0)
			Movement->MaxSpeed = Movement->InitialSpeed;
		SetActorTickEnabled(true);
	}
}

void AWBoltProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Component = Movement->HomingTargetComponent.Get();
	if (!Component || !WCombatQueries::IsLivingHostile(GetOwner(), Component->GetOwner()))
	{
		// 사망/제거 후에는 재탐색하지 않고 마지막 진행 방향으로 날아간다.
		Movement->bIsHomingProjectile = false;
		Movement->HomingTargetComponent.Reset();
		SetActorTickEnabled(false);
	}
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
		// 발사 경로 사전 검사와 실제 이동이 같은 시전자·아군 제외 목록을 사용한다.
		TArray<AActor*> Ignored;
		WCombatQueries::GetSkillIgnoredActors(Caster, Ignored);
		for (AActor* Actor : Ignored)
		{
			Collision->IgnoreActorWhenMoving(Actor, true);
		}
	}

	Super::BeginPlay();

	// 유도·중력 없는 직선 볼트는 실제 초기 속도로 거리를 수명으로 환산한다. 기존 짧은 수명은 늘리지 않는다.
	const float Speed = Movement->Velocity.Size();
	if (MaxTravelDistance > 0.0f && Speed > UE_KINDA_SMALL_NUMBER)
	{
		const float FlightSeconds = MaxTravelDistance / Speed;
		SetLifeSpan(GetLifeSpan() > 0.0f ? FMath::Min(GetLifeSpan(), FlightSeconds) : FlightSeconds);
	}
}

void AWBoltProjectile::OnProjectileStopped(const FHitResult& Hit)
{
	if (bHasImpacted)
	{
		return;
	}
	bHasImpacted = true;
	AActor* HitActor = Hit.GetActor();
	const auto* HitHealth = IsValid(HitActor) ? HitActor->FindComponentByClass<UWHealthComponent>() : nullptr;
	const bool bEnemyHit = WCombatQueries::IsLivingHostile(GetOwner(), HitActor) && HitHealth->CanReceiveSupport();
	// 발사 섬광과 실제 첫 차단 충돌을 구분할 수 있도록 맞은 Actor·컴포넌트를 남긴다.
	UE_LOG(LogWSkills, Verbose, TEXT("Bolt impact projectile=%s caster=%s actor=%s component=%s self=%d penetrating=%d"),
		*GetName(), *GetNameSafe(GetOwner()), *GetNameSafe(HitActor), *GetNameSafe(Hit.GetComponent()),
		HitActor == GetOwner(), Hit.bStartPenetrating);
	if (IsValid(HitActor) && HitActor != GetOwner())
	{
		// 오브젝트와 바닥 타일 모두 투사체가 실제로 부딪힌 몸체에서 환경 효과를 처리한다.
		if (auto* Fire = UWFireStateComponent::FindForSurface(Hit.GetComponent()))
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

	// 범위 진압은 환경 명중에도 전달한다. 직접 부위의 진압은 위 경로에서 한 번만 처리한다.
	if (Hit.bBlockingHit && !IsActorBeingDestroyed())
	{
		const WAbilityHitEffects::FImpactContext Impact { SkillTags, SuppressionPower, bEnemyHit };
		for (const auto& Effect : HitEffects)
			WAbilityHitEffects::Apply(GetOwner(), Hit, Effect, Impact);
	}

	if (Hit.bBlockingHit)
	{
		// 환경과 전투 판정을 마친 뒤 실제 충돌 위치에서 연출만 재생한다.
		WAbilityCue::PlayBurst(this, ImpactCue, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}

	Destroy();
}

float AWBoltProjectile::GetDefaultTravelDistance() const
{
	return Movement->InitialSpeed * InitialLifeSpan;
}
