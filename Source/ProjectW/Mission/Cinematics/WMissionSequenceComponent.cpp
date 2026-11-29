// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionSequenceComponent.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"

bool UWMissionSequenceComponent::TryPlay(TSoftObjectPtr<ULevelSequence> Sequence, FWMissionSequenceEnded Completion)
{
	CancelWithoutContinuation();
	ULevelSequence* Asset = Sequence.LoadSynchronous();
	if (!Asset)
		return false;

	FMovieSceneSequencePlaybackSettings Settings;
	Settings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	ALevelSequenceActor* Actor = nullptr;
	Player = ULevelSequencePlayer::CreateLevelSequencePlayer(this, Asset, Settings, Actor);
	SequenceActor = Actor;
	if (!Player || Player->GetDuration().AsSeconds() <= 0)
	{
		CancelWithoutContinuation();
		return false;
	}

	OnEnded = MoveTemp(Completion);
	bActive = true;
	Player->OnFinished.AddDynamic(this, &ThisClass::HandleEnded);
	Player->OnStop.AddDynamic(this, &ThisClass::HandleEnded);
	Player->Play();
	// 시작 자체가 실패한 경우에도 완료 대기 상태에 갇히지 않는다.
	if (bActive && !Player->IsPlaying())
		HandleEnded();

	return true;
}

void UWMissionSequenceComponent::HandleEnded()
{
	if (!bActive)
		return;

	// 먼저 재진입을 닫고 구독·연출 상태를 정리한다. 종료와 중단 알림이 겹쳐도 한 번만 전달한다.
	FWMissionSequenceEnded Continuation = MoveTemp(OnEnded);
	CancelWithoutContinuation();
	Continuation.ExecuteIfBound();
}

void UWMissionSequenceComponent::CancelWithoutContinuation()
{
	bActive = false;
	OnEnded.Unbind();
	if (Player)
	{
		Player->OnFinished.RemoveAll(this);
		Player->OnStop.RemoveAll(this);
		Player->Stop();
		Player = nullptr;
	}
	if (IsValid(SequenceActor))
		SequenceActor->Destroy();

	SequenceActor = nullptr;
}

void UWMissionSequenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 월드 종료는 다음 단계 요청을 보내지 않는다. 이전 시도의 콜백도 함께 제거한다.
	CancelWithoutContinuation();
	Super::EndPlay(EndPlayReason);
}
