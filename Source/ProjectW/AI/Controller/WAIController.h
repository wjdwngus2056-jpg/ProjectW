// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "WAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
enum class EWAIAction : uint8;

/** 공용 인지·대상 확인·이동/스킬 요청. 전투 규칙과 미션 진행은 해당 도메인이 승인한다. */
UCLASS()
class PROJECTW_API AWAIController : public AAIController
{
	GENERATED_BODY()

public:
	AWAIController();
	void StartAgent();
	void StopAgent();
	void SetFollowLeader(AActor* Leader);
	bool TryExecuteAction(EWAIAction Action);
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	AActor* RefreshHostileTarget();
	bool RequestMoveToTarget(AActor* Target, float AcceptanceRadius);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAIPerceptionComponent> Senses;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> Sight;
	TWeakObjectPtr<AActor> FollowLeader;
	TWeakObjectPtr<AActor> MoveTarget;
	// 프로필 공유 정의가 아닌 Controller별 다음 공격 후보 위치다.
	int32 NextAttackIndex = 0;
};
