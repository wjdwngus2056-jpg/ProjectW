// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WAreaPulseSettings.generated.h"

/** 지정 지점의 반복 타격/흡인 설정이다. 미션 정의를 복사하며 실행 상태는 Ability가 소유한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAreaPulseSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1", ClampMax = "8"))
	int32 PulseCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.05"))
	float PulseInterval = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "3"))
	float PullDuration = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1"))
	float PullSpeed = 600;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1"))
	float PullStopDistance = 45;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "0.99"))
	float SlowReduction = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.05", ClampMax = "60"))
	float SlowDuration = 1.5f;

	/** 완료 강화가 연장할 상태 ID. 대상의 공용 정의·저항·허용 조건은 그대로 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName WetStatusId = TEXT("Wet");

	bool IsValid() const
	{
		return PulseCount >= 1 && PulseCount <= 8 && FMath::IsFinite(PulseInterval) && PulseInterval >= 0.05f &&
			FMath::IsFinite(PullDuration) && PullDuration >= 0 && PullDuration <= 3 &&
			FMath::IsFinite(PullSpeed) && PullSpeed > 0 && PullSpeed <= 2000 &&
			FMath::IsFinite(PullStopDistance) && PullStopDistance > 0 &&
			FMath::IsFinite(SlowReduction) && SlowReduction >= 0 && SlowReduction < 1 &&
			FMath::IsFinite(SlowDuration) && SlowDuration > 0 && SlowDuration <= 60 && !WetStatusId.IsNone();
	}
};

/** 반복 완료/중심부 강화의 정의 사본. 이번 시전 중 획득한 값은 다음 활성화부터 사용한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAreaPulseUpgrade
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "30"))
	float CompletionStatusSeconds = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "5"))
	float CenterDamageRatio = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.01", ClampMax = "1"))
	float CenterRadiusRatio = 0.4f;

	bool HasEffect() const { return CompletionStatusSeconds != 0 || CenterDamageRatio != 0; }
	bool IsValid() const
	{
		return FMath::IsFinite(CompletionStatusSeconds) && CompletionStatusSeconds >= 0 && CompletionStatusSeconds <= 30 &&
			FMath::IsFinite(CenterDamageRatio) && CenterDamageRatio >= 0 && CenterDamageRatio <= 5 &&
			FMath::IsFinite(CenterRadiusRatio) && CenterRadiusRatio > 0 && CenterRadiusRatio <= 1;
	}
};
