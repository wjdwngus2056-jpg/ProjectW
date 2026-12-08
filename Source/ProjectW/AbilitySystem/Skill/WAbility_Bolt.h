// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "Templates/SubclassOf.h"
#include "Engine/DataTable.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_Bolt.generated.h"

class AWBoltProjectile;

/** 스킬 요청의 표면 위치·대상·방향을 사용해 볼트 한 발을 발사한다. */
UCLASS()
class PROJECTW_API UWAbility_Bolt : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_Bolt();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;

private:
	FVector ResolveLaunchDirection(const FWAbilityContext& Context, AActor* Caster, const FVector& Origin) const;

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
};
