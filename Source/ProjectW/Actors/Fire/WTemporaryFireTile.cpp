// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTemporaryFireTile.h"

#include "Components/StaticMeshComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"

AWTemporaryFireTile::AWTemporaryFireTile()
{
	bGroundTile = true;
	FireState->bStartsBurning = true;
	FireState->SpreadSettings.IgnitionProbability = 0;
	FireState->MaximumBurnResistance = 10000;
	FireState->ReignitionDelay = 5;
	// 걷기는 기존 바닥이 지지한다. 이 얇은 표면은 스킬 명중과 환경 범위 질의에만 응답한다.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void AWTemporaryFireTile::Configure(float CellSize, float Lifetime)
{
	check(!HasActorBegunPlay());
	// BP 외형 변형에도 장판 전용 수명·무확산 규칙은 보장한다.
	FireState->bStartsBurning = true;
	FireState->SpreadSettings.IgnitionProbability = 0;
	FireState->ReignitionDelay = FMath::Max(5.0f, Lifetime + 0.1f);
	FireState->MaximumBurnResistance = FMath::Max(10000.0f, Lifetime * FireState->BurnResistanceLossPerSecond + 1);
	Body->SetRelativeScale3D(FVector(CellSize / 100, CellSize / 100, 0.04));
	FlameVisual->SetRelativeScale3D(FVector(CellSize / 150, CellSize / 150, 0.5));
	FlameVisual->SetRelativeLocation(FVector(0, 0, 25));
	InitialLifeSpan = Lifetime;
}

void AWTemporaryFireTile::EndPlay(const EEndPlayReason::Type Reason)
{
	// 취소·수명 만료·월드 제거가 같은 경로를 사용한다. 지지 바닥이나 일반 화재는 만지지 않는다.
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	FireState->SetSimulationEnabled(false);
	Super::EndPlay(Reason);
}
