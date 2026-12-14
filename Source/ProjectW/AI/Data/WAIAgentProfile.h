// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WAIAgentProfile.generated.h"

class UBehaviorTree;

/** 거리별 공격 후보. 최대 거리가 0이면 Ability의 실제 AI 사거리 힌트를 사용한다. */
USTRUCT(BlueprintType)
struct FWAIDistanceAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Attack")
	FName AbilityId;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = "0"))
	float MinimumDistance = 0;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = "0"))
	float MaximumDistance = 0;
};

/** 역할 정의만 보관한다. 대상·이동·체력·쿨다운 등 실행 상태는 Actor/Controller가 소유한다. */
UCLASS(BlueprintType)
class PROJECTW_API UWAIAgentProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="AI")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditAnywhere, Category="AI")
	uint8 TeamId = 2;

	UPROPERTY(EditAnywhere, Category="AI")
	TArray<uint8> HostileTeamIds = { 1 };

	UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="100"))
	float SightRadius = 1500;

	UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="0", ClampMax="180"))
	float SightHalfAngle = 85;

	/** 켜면 전방 시야각 대신 전방위 시야와 경계/전투 거리의 히스테리시스를 사용한다. 벽 차단은 유지한다. */
	UPROPERTY(EditAnywhere, Category = "AI|Awareness")
	bool bUseProximityAwareness = false;

	UPROPERTY(EditAnywhere, Category = "AI|Awareness", meta = (ClampMin = "100"))
	float AlertRadius = 900;

	UPROPERTY(EditAnywhere, Category = "AI|Awareness", meta = (ClampMin = "1"))
	float CombatEnterRadius = 550;

	UPROPERTY(EditAnywhere, Category = "AI|Awareness", meta = (ClampMin = "100"))
	float CombatExitRadius = 1200;

	UPROPERTY(EditAnywhere, Category = "AI|Awareness", meta = (ClampMin = "1"))
	float AlertTurnRate = 360;

	UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="1"))
	float MoveSpeed = 220;

	UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="100"))
	float FollowDistance = 230;

	/** 유지형 공격을 한 번 요청했을 때 사용할 최대 시전 시간이다. */
	UPROPERTY(EditAnywhere, Category = "AI|Combat", meta = (ClampMin = "0.1"))
	float SkillHoldSeconds = 1.5f;

	/** 비어 있으면 기존 기본/특수 슬롯 정책이다. 지정하면 사용 가능한 ID를 순환 선택한다. */
	UPROPERTY(EditAnywhere, Category = "AI|Combat")
	TArray<FName> AttackAbilityIds;

	/** 비어 있으면 기존 슬롯/순환 정책을 유지한다. 지정하면 거리 안의 준비된 공격을 먼저 선택한다. */
	UPROPERTY(EditAnywhere, Category = "AI|Combat")
	TArray<FWAIDistanceAttack> DistanceAttacks;
};
