// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WPlayerProgression.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WProgressionSaveStore.h"

DEFINE_LOG_CATEGORY(LogWProgression);

void UWPlayerProgression::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	OwnerId = FGuid::NewGuid();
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
	if (!LoadoutRules.Initialize(GetDefault<UWItemSettings>()->CircleTable.LoadSynchronous(),
		GetDefault<UWLoadoutSettings>()->HotbarTable.LoadSynchronous(), Rules, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Loadout definitions: %s"), *LastError);
		return;
	}
	Slot = FString::Printf(TEXT("PlayerProgression_%d"), GetLocalPlayer()->GetLocalPlayerIndex());
	if (!FWProgressionSaveStore::Load(Slot, State, Revision, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Progression load blocked: %s"), *LastError);
		return;
	}
	// 낙수격의 새 선행은 무료 기본 노드다. 디스크 로드 성공 뒤 사본에만 보강하고 검증한다.
	// 손상 저장·다른 누락 선행은 복구로 가장하지 않으며 이전 은행과 사용자 선택을 보존한다.
	auto Candidate = State;
	const bool bAdded = Rules.AddInitialNodes(Candidate);
	if (!Rules.ValidateState(Candidate, LastError) || !LoadoutRules.Validate(Candidate, Rules, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Progression validation blocked: %s"), *LastError);
		return;
	}
	const bool bMigrated = LoadoutRules.Migrate(Candidate, Rules, Revision > 0);
	if ((bAdded || bMigrated) && Commit(Candidate) != EWProgressionResult::Accepted)
		return;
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
	if (!Rules.ValidateState(Candidate, Error) || !LoadoutRules.Validate(Candidate, Rules, Error))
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

EWProgressionResult UWPlayerProgression::TryEquip(const FWLearnedSkillDrag& Request, EWAbilitySlot TargetSlot)
{
	// 구형 화면의 요청은 새 저장에 섞지 않는다. 서클·단축바는 별도 안정 ID를 사용한다.
	if (State.LoadoutVersion != 0)
		return EWProgressionResult::WrongSlot;
	if (!bReady)
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = Rules.Equip(Candidate, Request, OwnerId, Revision, TargetSlot);
	if (Result != EWProgressionResult::Accepted)
		return Result;
	// 같은 슬롯에 다시 놓는 것은 성공한 무변경 요청이다. 세대·쿨다운·저장을 반복하지 않는다.
	if (State.EquippedNodes.FindRef(TargetSlot) == Request.NodeId)
		return EWProgressionResult::Accepted;
	return Commit(Candidate);
}

EWProgressionResult UWPlayerProgression::CanPlaceSkill(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar) const
{
	if (!bReady)
		return EWProgressionResult::Unavailable;
	auto Candidate = State;
	return LoadoutRules.Place(Candidate, Rules, Request, OwnerId, Revision, Target, bHotbar);
}

EWProgressionResult UWPlayerProgression::TryPlaceSkill(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar)
{
	if (!bReady || bTransaction)
		return bTransaction ? EWProgressionResult::Busy : EWProgressionResult::Unavailable;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = LoadoutRules.Place(Candidate, Rules, Request, OwnerId, Revision, Target, bHotbar);
	if (Result != EWProgressionResult::Accepted)
		return Result;
	if (State.CircleNodes.OrderIndependentCompareEqual(Candidate.CircleNodes) &&
		State.HotbarNodes.OrderIndependentCompareEqual(Candidate.HotbarNodes))
		return EWProgressionResult::Accepted;
	return Commit(Candidate);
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
