// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "BTService_WAwareness.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "ProjectW/AI/Controller/WAIController.h"

UBTService_WAwareness::UBTService_WAwareness()
{
	NodeName = TEXT("Update alert and combat targets");
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	Interval = 0.2f;
	RandomDeviation = 0;
	bCallTickOnSearchStart = true;
}

void UBTService_WAwareness::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	if (auto* AI = Cast<AWAIController>(OwnerComp.GetAIOwner()))
	{
		AI->UpdateAwareness();
	}
}
