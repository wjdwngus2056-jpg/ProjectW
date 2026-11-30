// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionGameState.h"

FWMissionStatus AWMissionGameState::GetStatusSnapshot() const
{
	// 상태 소유권은 유지하고, 늦게 접속한 수신자에도 같은 값 복사본을 제공한다.
	FWMissionStatus Snapshot;
	Snapshot.AttemptId = AttemptId;
	Snapshot.MissionId = MissionId;
	Snapshot.Phase = Phase;
	Snapshot.CompletedObjectives = GetCompletedObjectives();
	Snapshot.RequiredObjectives = RequiredObjectives;
	Snapshot.bRescueCompleted = IsObjectiveCompleted(TEXT("RescueCitizen"));
	Snapshot.bHasResult = bHasResult;
	Snapshot.Result = Result;
	Snapshot.TravelError = TravelError;
	return Snapshot;
}

void AWMissionGameState::NotifyStateChanged()
{
	OnMissionStateChanged.Broadcast(GetStatusSnapshot());
}
