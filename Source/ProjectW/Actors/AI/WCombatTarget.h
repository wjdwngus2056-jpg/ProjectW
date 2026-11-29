// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "WCombatTarget.generated.h"

class UWMissionObjectiveComponent;

/** 지정 처치 대상만 갖는 목표 연결. AI 판단과 일반 동행 NPC에 미션 보고를 강제하지 않는다. */
UCLASS()
class PROJECTW_API AWCombatTarget : public AWAICharacter
{
	GENERATED_BODY()

public:
	AWCombatTarget();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void ReportDeath();

	UPROPERTY(VisibleAnywhere, Category="Mission")
	TObjectPtr<UWMissionObjectiveComponent> Objective;
	bool bCombatOpened = false;
};
