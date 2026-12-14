// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "BehaviorTree/BTService.h"
#include "BTService_WAwareness.generated.h"

/** 인지의 최신 대상/거리를 Controller에 조회해 Blackboard를 갱신한다. 노드는 개별 AI 상태를 보유하지 않는다. */
UCLASS()
class PROJECTW_API UBTService_WAwareness : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_WAwareness();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
