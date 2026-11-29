// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WFirePropagation.generated.h"

class AActor;

/** 몬스터 발화원과 불붙은 표면이 공유하는 확산 정의. 확률은 틱이 아닌 지정 주기마다 적용한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWFireSpreadSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float Radius = 350;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float IgnitionProbability = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.1"))
	float Interval = 1;
};

/** 확산 후보·거리·시야만 공통 처리한다. 발화 가능 여부와 연소 내구도는 대상 컴포넌트 책임이다. */
namespace WFirePropagation
{
	void TickSpread(AActor* Source, float DeltaTime, float& Elapsed, const FWFireSpreadSettings& Settings);
	FVector GetSurfacePoint(const AActor* Actor);
}
