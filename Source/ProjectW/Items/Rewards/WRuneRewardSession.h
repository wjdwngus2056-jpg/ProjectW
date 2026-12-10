// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WRuneRewardSession.generated.h"

class AWRuneRewardPickup;
DECLARE_MULTICAST_DELEGATE(FWRuneSelectionChanged);

/** 요청자의 현재 선택 지점만 연결한다. 후보·소진은 월드 보상이, 보유는 인벤토리가 소유한다. */
UCLASS()
class PROJECTW_API UWRuneRewardSession : public UActorComponent
{
	GENERATED_BODY()

public:
	bool Open(AWRuneRewardPickup* Reward);
	void Close();
	void CloseIfReward(const AWRuneRewardPickup* Reward);
	AWRuneRewardPickup* GetReward() const { return ActiveReward.Get(); }
	FWRuneSelectionChanged OnChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TWeakObjectPtr<AWRuneRewardPickup> ActiveReward;
};
