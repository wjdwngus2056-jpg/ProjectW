// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WBoltProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/** Bolt 계열 스킬이 발사하는 직선 투사체 */
UCLASS()
class PROJECTW_API AWBoltProjectile : public AActor
{
	GENERATED_BODY()

public:
	AWBoltProjectile();

	void SetDamage(float InDamage);

	/** Ability가 발사 전에 넘긴 속성과 환경 효과의 실행 스냅샷이다. 명중 방식은 투사체가 결정한다. */
	void SetEnvironmentalImpact(const FGameplayTagContainer& InSkillTags, float InSuppressionPower,
		const FWFireIgnitionChance& InIgnitionChance);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnProjectileStopped(const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<UProjectileMovementComponent> Movement;

	float Damage = 0.0f;
	float SuppressionPower = 0;
	FGameplayTagContainer SkillTags;
	FWFireIgnitionChance IgnitionChance;
	bool bHasImpacted = false;
};
