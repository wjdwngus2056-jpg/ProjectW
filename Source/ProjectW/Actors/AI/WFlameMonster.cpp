// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFlameMonster.h"
#include "ProjectW/Actors/Components/WFireEmitterComponent.h"

AWFlameMonster::AWFlameMonster()
{
	FireEmitter = CreateDefaultSubobject<UWFireEmitterComponent>(TEXT("FireEmitter"));
	FireEmitter->SpreadSettings.Radius = 500;
}

void AWFlameMonster::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 기존 구조 선행 조건·사망·미션 종료의 AI 활성 상태를 그대로 따른다.
	FireEmitter->SetEmissionEnabled(IsAgentEnabled());
}
