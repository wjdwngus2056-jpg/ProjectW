// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/Actors/WorldObjects/WFireSource.h"
#include "WTemporaryFireTile.generated.h"

/** 일반 맵 화재를 변경하지 않는 장판 전용 표면. 발화·물 명중 진압·표현만 기존 컴포넌트를 사용한다. */
UCLASS()
class PROJECTW_API AWTemporaryFireTile : public AWFireSource
{
	GENERATED_BODY()

public:
	AWTemporaryFireTile();

	/** deferred spawn의 FinishSpawning 전에만 호출한다. 수명은 일반 화재 내구도와 무관하다. */
	void Configure(float CellSize, float Lifetime);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
