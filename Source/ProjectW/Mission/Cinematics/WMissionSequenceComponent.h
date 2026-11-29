// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WMissionSequenceComponent.generated.h"

class ULevelSequence;
class ULevelSequencePlayer;
class ALevelSequenceActor;

DECLARE_DELEGATE(FWMissionSequenceEnded);

/** 선택 연출의 재생·중단 정리만 담당한다. 진행·결과·이동 결정은 GameMode에 돌려준다. */
UCLASS()
class PROJECTW_API UWMissionSequenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** 미지정·로드/재생 불가이면 false. 완료·중단은 받은 콜백을 최대 한 번 실행한다. */
	bool TryPlay(TSoftObjectPtr<ULevelSequence> Sequence, FWMissionSequenceEnded Completion);
	void CancelWithoutContinuation();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleEnded();

	UPROPERTY(Transient)
	TObjectPtr<ULevelSequencePlayer> Player;

	UPROPERTY(Transient)
	TObjectPtr<ALevelSequenceActor> SequenceActor;

	FWMissionSequenceEnded OnEnded;
	bool bActive = false;
};
