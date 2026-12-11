// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "WMovementStatusComponent.generated.h"

/** 이전 저장본 참조 검사용 빈 타입. 둔화 상태는 UWStatusEffectComponent만 소유한다. */
UCLASS()
class PROJECTW_API UWMovementStatusComponent : public UActorComponent
{
	GENERATED_BODY()

};

/** 플레이어/AI의 현재 이동 보정 위에 상태 배율만 합성한다. */
UCLASS()
class PROJECTW_API UWStatusCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual float GetMaxSpeed() const override;
};
