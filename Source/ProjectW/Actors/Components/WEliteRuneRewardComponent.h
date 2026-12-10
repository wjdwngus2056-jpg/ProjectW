// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "WEliteRuneRewardComponent.generated.h"

/** 명시적으로 지정한 엘리트의 최초 사망만 보상으로 바꾼다. 목표 집계·일반 적 행동은 변경하지 않는다. */
UCLASS(ClassGroup=(Items), meta=(BlueprintSpawnableComponent))
class PROJECTW_API UWEliteRuneRewardComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Elite Reward")
	bool bElite = false;

	UPROPERTY(EditAnywhere, Category="Elite Reward", meta=(RowType="/Script/ProjectW.WRuneDropProfile", EditCondition="bElite"))
	FDataTableRowHandle RewardProfile;

	/** 재현용 검증 시드만 고정한다. 기본 출동에서는 보상별 새 시드를 사용한다. */
	UPROPERTY(EditAnywhere, Category="Elite Reward")
	bool bUseFixedSeed = false;

	UPROPERTY(EditAnywhere, Category="Elite Reward", meta=(EditCondition="bUseFixedSeed"))
	int32 RewardSeed = 2701;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void OnDeath();
	bool bDeathHandled = false;
};
