// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneRewardSession.h"
#include "ProjectW/Actors/WorldObjects/WRuneRewardPickup.h"

bool UWRuneRewardSession::Open(AWRuneRewardPickup* Reward)
{
	if (!IsValid(Reward) || !Reward->CanInteract(GetOwner()))
		return false;
	if (ActiveReward.Get() != Reward)
	{
		ActiveReward = Reward;
		OnChanged.Broadcast();
	}
	return true;
}

void UWRuneRewardSession::Close()
{
	if (!ActiveReward.IsExplicitlyNull())
	{
		ActiveReward.Reset();
		OnChanged.Broadcast();
	}
}

void UWRuneRewardSession::CloseIfReward(const AWRuneRewardPickup* Reward)
{
	// EndPlay 중 약한 참조가 이미 무효 표시되어도 자신이 열었던 세션만 정확히 닫는다.
	if (ActiveReward.Get(true) == Reward)
		Close();
}

void UWRuneRewardSession::EndPlay(const EEndPlayReason::Type Reason)
{
	Close();
	OnChanged.Clear();
	Super::EndPlay(Reason);
}
