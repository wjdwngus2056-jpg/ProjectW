// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCombatTarget.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"

AWCombatTarget::AWCombatTarget()
{
	bStartsDormant = true;
	Objective = CreateDefaultSubobject<UWMissionObjectiveComponent>(TEXT("Objective"));
	Objective->PrerequisiteObjectiveIds = { TEXT("RescueCitizen") };
	Health->MaxHealth = 60;
}

void AWCombatTarget::BeginPlay()
{
	Super::BeginPlay();
	// 등록 목표의 실제 최초 사망 전이만 보고한다. Destroy/시각 표시로 처치를 추정하지 않는다.
	Health->OnDied.AddUObject(this, &ThisClass::ReportDeath);
	SetAgentEnabled(false);
}

void AWCombatTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bCombatOpened && !Health->IsDead() && Objective->CanReportCompletion())
	{
		// 구조 담당 API가 수락한 선행 목표 뒤에만 인지·스킬·피해 접수를 함께 연다.
		bCombatOpened = true;
		SetAgentEnabled(true);
		UE_LOG(LogTemp, Log, TEXT("Combat ObjectiveOpened Id=%s"), *Objective->GetObjectiveId().ToString());
	}
}

void AWCombatTarget::ReportDeath()
{
	if (bCombatOpened && Health->IsDead() && Objective->TryComplete())
	{
		UE_LOG(LogTemp, Log, TEXT("Combat DeathReported Id=%s"), *Objective->GetObjectiveId().ToString());
	}
}
