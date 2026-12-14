// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "WAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class AWAICharacter;
class UWSkillComponent;
class UWAbility;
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
	/** BT 서비스가 관측 값만 갱신한다. 경계/전투 분기의 선택은 Blackboard Decorator가 담당한다. */
	void UpdateAwareness();
	virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	AActor* RefreshHostileTarget();
	bool RequestMoveToTarget(AActor* Target, float AcceptanceRadius);
	bool ExecuteDistanceAttack(AWAICharacter* Agent, AActor* Target, UWSkillComponent* Skills);
	bool RequestAttack(AWAICharacter* Agent, AActor* Target, const UWAbility* Ability);
	void HandleDamaged(float Amount, AActor* Source);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAIPerceptionComponent> Senses;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> Sight;
	TWeakObjectPtr<AActor> FollowLeader;
	TWeakObjectPtr<AActor> MoveTarget;
	// 공유 BT/프로필에는 인지 대상을 저장하지 않는다. 전투 대상은 해제 거리까지 유지하되 벽 뒤 위치를 추적하지 않는다.
	TWeakObjectPtr<AActor> AlertTarget;
	TWeakObjectPtr<AActor> CombatTarget;
	TWeakObjectPtr<AActor> DamageTarget;
	double DamageKnownUntil = 0;
	// 프로필 공유 정의가 아닌 Controller별 다음 공격 후보 위치다.
	int32 NextAttackIndex = 0;
};
