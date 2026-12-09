// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WAIAgentProfile.generated.h"

class UBehaviorTree;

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
};
