// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "BTTask_WAction.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "ProjectW/AI/Controller/WAIController.h"

UBTTask_WAction::UBTTask_WAction()
{
	NodeName = TEXT("Request shared AI action");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_WAction::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory)
{
	auto* Controller = Cast<AWAIController>(OwnerComp.GetAIOwner());

	if (!Controller || !Controller->TryExecuteAction(Action))
		return EBTNodeResult::Failed;

	// 메모리는 트리 인스턴스별이다. 공유 노드 UObject에 개별 NPC의 시간을 기록하지 않는다.
	*reinterpret_cast<float*>(Memory) = 0.2f;
	return EBTNodeResult::InProgress;
}

void UBTTask_WAction::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* Memory, float DeltaSeconds)
{
	float& Remaining = *reinterpret_cast<float*>(Memory);
	Remaining -= DeltaSeconds;
	if (Remaining <= 0)
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}
