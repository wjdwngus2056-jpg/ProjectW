// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WPlayerProgression.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WProgressionSaveStore.h"

DEFINE_LOG_CATEGORY(LogWProgression);

void UWPlayerProgression::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NodeTable = GetDefault<UWProgressionSettings>()->NodeTable.LoadSynchronous();
	TArray<FString> Errors;
	if (!Rules.Initialize(NodeTable, Errors))
	{
		LastError = FString::Join(Errors, TEXT("\n"));
		UE_LOG(LogWProgression, Error, TEXT("SkillTree definitions: %s"), *LastError);
		return;
	}
	for (const auto& Entry : Rules.GetNodes())
		EffectDefinitions.Add(Entry.Value.Effect.Get());
	Slot = FString::Printf(TEXT("PlayerProgression_%d"), GetLocalPlayer()->GetLocalPlayerIndex());
	if (!FWProgressionSaveStore::Load(Slot, State, Revision, LastError) || !Rules.ValidateState(State, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Progression load blocked: %s"), *LastError);
		return;
	}
	bReady = true;
	UE_LOG(LogWProgression, Log, TEXT("Progression ready revision=%lld currency=%lld learned=%d receipts=%d"),
		Revision, State.Currency, State.LearnedNodes.Num(), State.RewardReceipts.Num());
}

void UWPlayerProgression::Deinitialize()
{
	bReady = false;
	OnChanged.Clear();
	EffectDefinitions.Empty();
	NodeTable = nullptr;
	Super::Deinitialize();
}

EWProgressionResult UWPlayerProgression::Commit(const FWProgressionState& Candidate)
{
	FString Error;
	if (!Rules.ValidateState(Candidate, Error))
	{
		LastError = Error;
		return EWProgressionResult::InvalidState;
	}
	if (Revision == MAX_int64)
		return EWProgressionResult::Overflow;
	if (!FWProgressionSaveStore::Save(Slot, Candidate, Revision + 1, Error))
	{
		LastError = Error;
		UE_LOG(LogWProgression, Error, TEXT("Progression commit rejected: %s"), *Error);
		return EWProgressionResult::SaveFailed;
	}
	State = Candidate;
	++Revision;
	LastError.Empty();
	// 저장과 런타임의 한 번 확정 뒤 값 수신자만 갱신한다. 알림 중 재진입 요청은 거부한다.
	OnChanged.Broadcast();
	UE_LOG(LogWProgression, Log, TEXT("Progression committed revision=%lld currency=%lld learned=%d"),
		Revision, State.Currency, State.LearnedNodes.Num());
	return EWProgressionResult::Accepted;
}

EWProgressionResult UWPlayerProgression::TryPurchase(FName NodeId)
{
	if (!bReady)
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = Rules.Purchase(Candidate, NodeId);
	return Result == EWProgressionResult::Accepted ? Commit(Candidate) : Result;
}

EWProgressionResult UWPlayerProgression::TryEquip(FName NodeId)
{
	if (!bReady)
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = Rules.Equip(Candidate, NodeId);
	return Result == EWProgressionResult::Accepted ? Commit(Candidate) : Result;
}

EWProgressionResult UWPlayerProgression::TryRewardSuccess(const FWMissionResult& Result, int64 BaseAmount, int64& GrantedAmount)
{
	GrantedAmount = 0;
	if (!bReady)
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	if (!Result.bSucceeded || Result.RequiredObjectives <= 0 || Result.CompletedObjectives != Result.RequiredObjectives)
		return EWProgressionResult::InvalidReward;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Status = Rules.Reward(Candidate, Result.AttemptId, Result.MissionId, BaseAmount, GrantedAmount);
	if (Status != EWProgressionResult::Accepted)
		return Status;
	const auto Saved = Commit(Candidate);
	if (Saved != EWProgressionResult::Accepted)
		GrantedAmount = 0;
	return Saved;
}
