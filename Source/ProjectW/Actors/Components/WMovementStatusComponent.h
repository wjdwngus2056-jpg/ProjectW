// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "WMovementStatusComponent.generated.h"

/** 피격 대상이 둔화 수명을 소유한다. 기본 이동값을 저장하거나 덮어쓰지 않는다. */
UCLASS()
class PROJECTW_API UWMovementStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	bool RefreshSlow(AActor* Source, FName EffectId, float Reduction, float Duration);
	float GetSpeedMultiplier() const;
	void RemoveSource(const AActor* Source);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FSlow
	{
		TWeakObjectPtr<AActor> Source;
		FName Id;
		float Multiplier = 1;
		double Until = 0;
	};
	void Prune();
	TArray<FSlow> Slows;
	FTimerHandle ExpirationTimer;
};

/** 플레이어/AI의 현재 이동 보정 위에 상태 배율만 합성한다. */
UCLASS()
class PROJECTW_API UWStatusCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual float GetMaxSpeed() const override;
};
