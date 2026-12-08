// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WFirePropagation.generated.h"

class AActor;
class UWFireStateComponent;

/** 몬스터 발화원과 불붙은 표면이 공유하는 확산 정의. 확률은 틱이 아닌 지정 주기마다 적용한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWFireSpreadSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float Radius = 350;

	/** 확산 시도 한 번의 기본값. 몬스터/스킬 추가값과 합산한 뒤 최종 확률을 제한한다. */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float IgnitionProbability = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.1"))
	float Interval = 1;
};

/** 이번 발화 시도의 확률 값 복사본. 추가값은 배율이 아닌 퍼센트포인트이며 최종값만 0~1로 제한한다. */
struct PROJECTW_API FWFireIgnitionChance
{
	float BaseProbability = FWFireSpreadSettings().IgnitionProbability;
	float SourceAdditionalProbability = 0;
	float SkillAdditionalProbability = 0;

	bool IsValid() const;
	float GetProbability() const;
};

/** 확산 후보·거리·시야만 공통 처리한다. 발화 가능 여부와 연소 내구도는 대상 컴포넌트 책임이다. */
namespace WFirePropagation
{
	void TickSpread(AActor* Source, float DeltaTime, float& Elapsed, const FWFireSpreadSettings& Settings,
		float SourceAdditionalProbability = 0, const UWFireStateComponent* SourceState = nullptr);

	/** 속성 스킬이 실행 시 발화원의 기본/추가 확률과 자신의 추가값을 복사한다. */
	FWFireIgnitionChance MakeSkillIgnitionChance(const AActor* Source, float SkillAdditionalProbability);

	FVector GetSurfacePoint(const AActor* Actor);
}
