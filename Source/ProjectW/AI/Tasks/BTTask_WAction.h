// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_WAction.generated.h"

UENUM(BlueprintType)
enum class EWAIAction : uint8 { EngageHostile, FollowLeader, Idle, WatchHostile };

/** 트리 순서가 역할별 우선순위다. 공통 Controller에 의도만 요청하고 다음 선택까지 짧게 기다린다. */
UCLASS()
class PROJECTW_API UBTTask_WAction : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_WAction();

	UPROPERTY(EditAnywhere, Category="AI")
	EWAIAction Action = EWAIAction::Idle;
	virtual uint16 GetInstanceMemorySize() const override { return sizeof(float); }

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory, float DeltaSeconds) override;
};
