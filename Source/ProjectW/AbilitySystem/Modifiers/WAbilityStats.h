// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WAbilityStats.generated.h"

/** 실제 수신점이 연결된 스탯만 공개한다. 단위는 각 술법의 기본값과 같다. */
UENUM(BlueprintType)
enum class EWAbilityStat : uint8
{
	Suppression UMETA(DisplayName="진압량 (한 발 / 초당)"),
	CooldownSeconds UMETA(DisplayName="쿨다운 (초)"),
	Healing UMETA(DisplayName="회복량"),
	Damage UMETA(DisplayName="피해량 (한 발 / 초당)"),
	Range UMETA(DisplayName="실제 사거리 (cm)"),
	Radius UMETA(DisplayName="영역 반경 (cm)")
};

UENUM(BlueprintType)
enum class EWStatOperation : uint8
{
	Add UMETA(DisplayName="가산"),
	Ratio UMETA(DisplayName="비율 (0.25 = +25%)")
};

/** 정의에는 보정값만 저장하고 이번 실행의 최종값은 Ability가 소유한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAbilityStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWAbilityStat Stat = EWAbilityStat::Suppression;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWStatOperation Operation = EWStatOperation::Add;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Value = 0;

	bool IsValid() const;
};

/** 순서와 무관하게 (기본값 + 가산 합계) * (1 + 비율 합계)를 계산한다. */
namespace WAbilityStats
{
	PROJECTW_API float Resolve(EWAbilityStat Stat, float Base, const TArray<FWAbilityStatModifier>& Modifiers);
}
