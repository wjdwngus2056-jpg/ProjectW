// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "Templates/SubclassOf.h"
#include "Engine/DataTable.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "WAbility_Bolt.generated.h"

class AWBoltProjectile;

/** 스킬 요청의 표면 위치·대상·방향을 사용해 볼트 한 발을 발사한다. */
UCLASS()
class PROJECTW_API UWAbility_Bolt : public UWAbility
{
	GENERATED_BODY()

public:
	virtual TArray<EWAbilityStat> GetSupportedStats() const override { return { EWAbilityStat::CooldownSeconds, EWAbilityStat::Suppression, EWAbilityStat::Damage, EWAbilityStat::Range }; }
	UWAbility_Bolt();
	virtual bool SupportsHitEffects() const override { return true; }
	virtual bool ConfigureMissionVariant(const FWSpellVariantDefinition& Definition) override;
	virtual bool SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const override;

	/** 0이면 기존 볼트처럼 AI 자동 선택에서 제외한다. */
	virtual float GetAIUseRange() const override { return MaxRange; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void OnEnd(bool bCancelled) override;

private:
	FVector ResolveLaunchDirection(const FWAbilityContext& Context, AActor* Caster, const FVector& Origin) const;
	/** 유도형은 마우스 조준의 수평 방향을 사용하고 목표가 없을 때 기존 표면 조준으로 돌아간다. */
	FVector ResolveHomingForward(const FWAbilityContext& Context) const;
	void Launch(FWAbilityContext Context, FVector Origin, FVector Direction);
	AActor* FindHomingTarget(const FVector& Origin, const FVector& Forward) const;

	/** 기본값 false. 명시적인 변주/정의에서만 활성화하며 실행 중 변경하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Homing")
	FWBoltHomingSettings Homing;

	FWBoltHomingSettings ExecutionHoming;
	float ExecutionRange = 0;

	/** 단발 기본값은 유지한다. 보스 변형만 3~5회로 설정하고 한 실행/쿨다운으로 발사한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Burst", meta = (ClampMin = "1", ClampMax = "32"))
	int32 MinBurstCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Burst", meta = (ClampMin = "1", ClampMax = "32"))
	int32 MaxBurstCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Burst", meta = (ClampMin = "0.05"))
	float BurstInterval = 0.35f;

	int32 RemainingShots = 0;
	int32 TelegraphId = 0;

	/** 0은 기존 수명 사용. 양수이면 대상 요청의 거리와 직선 투사체 수명을 함께 제한한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt", meta = (ClampMin = "0.0"))
	float MaxRange = 0.0f;

	/** 준비 중에는 조준 방향을 고정하고, 발사 직전에 대상·사거리·엄폐를 다시 검사한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt", meta = (ClampMin = "0.0"))
	float WindupSeconds = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Presentation", meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle WindupCue;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Presentation", meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle LaunchCue;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt")
	TSubclassOf<AWBoltProjectile> ProjectileClass;

	/** 투사체가 첫 충돌을 확정했을 때 사용할 연출 행이다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Presentation", meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle ImpactCue;

	UPROPERTY(EditDefaultsOnly, Category = "Bolt", meta = (ClampMin = "0.0"))
	float Damage = 10.0f;

	/** 명중 시 별도로 전달할 환경 진압량. 물속성 여부는 대상의 가연성 컴포넌트가 검사한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt", meta = (ClampMin = "0.0"))
	float SuppressionPower = 25;

	/** 화염 속성으로 명중할 때 기본/발화원 확률에 더하는 값. 0.2는 +20%p다. */
	UPROPERTY(EditDefaultsOnly, Category = "Bolt|Fire", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AdditionalIgnitionProbability = 0;

	// 실행 인스턴스가 소유하고 정상 발사·취소·해제 모두에서 닫는 예고 연출이다.
	FWAbilityBeamCue WindupPresentation;
};
