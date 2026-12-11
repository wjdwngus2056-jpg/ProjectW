// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ProjectW/AbilitySystem/Combat/WAbilityHitEffect.h"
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

	/** 발사 방향을 계산할 때 사용할 충돌 구의 반경이다. */
	float GetCollisionRadius() const;

	/** 사거리 제한이 없는 기존 볼트의 예고 길이도 실제 속도·수명 정의에서 구한다. */
	float GetDefaultTravelDistance() const;

	void SetDamage(float InDamage);
	void SetHitEffects(const TArray<FWAbilityHitEffect>& Effects) { HitEffects = Effects; }

	/** 발사 전 설정을 복사한다. 기존 비행 탄은 다음 선택이나 장착 변경을 조회하지 않는다. */
	void SetHomingTarget(AActor* Target, float Acceleration);

	/** 직선 볼트의 발사 스냅샷. 0이면 기존 투사체 기본 수명을 유지한다. */
	void SetMaxTravelDistance(float InDistance) { MaxTravelDistance = InDistance; }
	void SetExtendedTravelRange(float Multiplier) { InitialLifeSpan *= Multiplier; }

	/** 발사 뒤 Ability가 종료돼도 명중 연출 행을 독립적으로 조회한다. */
	void SetImpactCue(const FDataTableRowHandle& InCue);

	/** Ability가 발사 전에 넘긴 속성과 환경 효과의 실행 스냅샷이다. 명중 방식은 투사체가 결정한다. */
	void SetEnvironmentalImpact(const FGameplayTagContainer& InSkillTags, float InSuppressionPower,
		const FWFireIgnitionChance& InIgnitionChance);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void OnProjectileStopped(const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Bolt")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(Transient)
	FDataTableRowHandle ImpactCue;

	UPROPERTY(Transient)
	TArray<FWAbilityHitEffect> HitEffects;

	float Damage = 0.0f;
	float MaxTravelDistance = 0.0f;
	float SuppressionPower = 0;
	FGameplayTagContainer SkillTags;
	FWFireIgnitionChance IgnitionChance;
	bool bHasImpacted = false;
};
