// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/Actors/AI/WCombatTarget.h"
#include "WFlameMonster.generated.h"

class UWFireEmitterComponent;

/** 기존 근접 이동·스킬·처치 보고를 재사용하고, 발화원 컴포넌트만 조합하는 화염 타입 적이다. */
UCLASS()
class PROJECTW_API AWFlameMonster : public AWCombatTarget
{
	GENERATED_BODY()

public:
	AWFlameMonster();

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UWFireEmitterComponent> FireEmitter;
};
