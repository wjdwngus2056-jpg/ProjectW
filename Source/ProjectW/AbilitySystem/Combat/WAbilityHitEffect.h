// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "WAbilityHitEffect.generated.h"

UENUM(BlueprintType, meta = (ScriptName = "WAbilityHitEffectKind"))
enum class EWAbilityHitEffect : uint8
{
	SplashDamage,
	MovementSlow,
	StatusContact
};

/** 시전 때 복사하는 명중 계약. 전달 방식과 대상에 남는 상태 수명은 분리한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAbilityHitEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName EffectId;

	/** HP 피해와 독립적인 접촉 입력. 지속 실행은 실제 접촉 초를 곱한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer ContactTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWAbilityHitEffect Kind = EWAbilityHitEffect::SplashDamage;

	/** 범위 피해는 발당/초당 피해, 둔화는 감소 비율이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Magnitude = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Radius = 220;

	/** 범위 안의 다른 가연성 부위에 원래 진압량을 전달하는 배율이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	float SuppressionScale = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Duration = 2.5f;

	/** 유지 실행에서 같은 대상의 접촉 시간을 모으는 간격이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ContactInterval = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle Cue;

	bool IsValid() const;
};

namespace WAbilityHitEffects
{
	/** 발사/접촉의 확정 속성과 진압량이다. 적 명중 승인과 환경 명중을 구분한다. */
	struct FImpactContext
	{
		FGameplayTagContainer SkillTags;
		float Suppression = 0;
		bool bEnemyHit = false;
	};

	/** 실제 차단 명중 뒤 호출한다. 범위 진압과 적 전용 효과는 각 조건으로 검증한다. */
	PROJECTW_API void Apply(AActor* Source, const FHitResult& Hit, const FWAbilityHitEffect& Effect,
		const FImpactContext& Impact, float DamageScale = 1);
	PROJECTW_API void ClearSource(AActor* Source);
}
