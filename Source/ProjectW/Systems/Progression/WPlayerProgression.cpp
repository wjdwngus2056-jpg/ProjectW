// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WPlayerProgression.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Mission/Data/WMissionRuntime.h"
#include "WProgressionSaveStore.h"
#include "ProjectW/FireStation/Training/WTrainingNpc.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"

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
	NpcTable = GetDefault<UWTrainingSettings>()->NpcTable.LoadSynchronous();
	if (!TrainingRules.Initialize(NpcTable, Rules, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Training definitions: %s"), *LastError);
		return;
	}
	for (const auto& Entry : Rules.GetNodes())
		EffectDefinitions.Add(Entry.Value.Effect.Get());
	BasicTable = GetDefault<UWLoadoutSettings>()->BasicSkillTable.LoadSynchronous();
	if (!LoadoutRules.InitializeBasics(GetDefault<UWItemSettings>()->CircleTable.LoadSynchronous(),
		GetDefault<UWLoadoutSettings>()->HotbarTable.LoadSynchronous(), BasicTable, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Loadout definitions: %s"), *LastError);
		return;
	}
	if (!CraftingRules.Initialize(LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Crafting definitions: %s"), *LastError);
		return;
	}
	Slot = FString::Printf(TEXT("PlayerProgression_%d"), GetLocalPlayer()->GetLocalPlayerIndex());
	if (!FWProgressionSaveStore::Load(Slot, State, Revision, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Progression load blocked: %s"), *LastError);
		return;
	}
	// 디스크 로드 성공 뒤 사본에만 기본형 장착을 이행한다. 이전 은행과 유효한 위치는 보존한다.
	auto Candidate = State;
	if (Candidate.LoadoutVersion < 0 || Candidate.LoadoutVersion > 2)
	{
		LastError = TEXT("Unsupported loadout save version");
		UE_LOG(LogWProgression, Error, TEXT("Progression load blocked: %s"), *LastError);
		return;
	}
	if (Candidate.NpcProgressionVersion < 0 || Candidate.NpcProgressionVersion > 1)
	{
		LastError = TEXT("Unsupported NPC progression version");
		return;
	}
	const bool bNpcMigrated = Candidate.NpcProgressionVersion == 0;
	Candidate.NpcProgressionVersion = 1;
	bool bArchived = false;
	// 퇴역 트리의 습득 이력은 보관만 한다. 새 훈련 ID나 효과로 자동 복원하지 않는다.
	for (FName Id : State.LearnedNodes)
		if (!Rules.GetNodes().Contains(Id))
		{
			Candidate.ArchivedLearnedNodes.Add(Id);
			Candidate.LearnedNodes.Remove(Id);
			bArchived = true;
		}
	const bool bAdded = Rules.AddInitialNodes(Candidate);
	const bool bMigrated = LoadoutRules.MigrateBasics(Candidate);
	if (!Rules.ValidateState(Candidate, LastError) || !LoadoutRules.ValidateBasics(Candidate, LastError) || !CraftingRules.Validate(Candidate, LastError) || !TrainingRules.ValidateState(Candidate, LastError))
	{
		UE_LOG(LogWProgression, Error, TEXT("Progression validation blocked: %s"), *LastError);
		return;
	}
	if ((bAdded || bMigrated || bArchived || bNpcMigrated) && Commit(Candidate) != EWProgressionResult::Accepted)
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
	BasicTable = nullptr;
	NpcTable = nullptr;
	Super::Deinitialize();
}

EWProgressionResult UWPlayerProgression::Commit(const FWProgressionState& Candidate)
{
	FString Error;
	if (!Rules.ValidateState(Candidate, Error) || !LoadoutRules.ValidateBasics(Candidate, Error) || !CraftingRules.Validate(Candidate, Error) || !TrainingRules.ValidateState(Candidate, Error))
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
	UE_LOG(LogWProgression, Log, TEXT("Progression committed revision=%lld currency=%lld learned=%d recruited=%d"),
		Revision, State.Currency, State.LearnedNodes.Num(), State.RecruitedNpcIds.Num());
	return EWProgressionResult::Accepted;
}

EWProgressionResult UWPlayerProgression::CanTrain(const AWTrainingNpc* Source, const FWTrainingRequest& Request) const
{
	if (!bReady || !CanEditLoadout() || HasPendingSettlement())
		return EWProgressionResult::Unavailable;
	if (Request.OwnerId != OwnerId || Request.Revision != Revision)
		return EWProgressionResult::StaleRequest;
	const auto* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	if (!IsValid(Source) || Source->GetWorld() != GetWorld() || Source->NpcId != Request.NpcId ||
		!Source->IsTrainingSession(PC, Request.SessionId))
		return EWProgressionResult::Unavailable;
	const auto* Npc = TrainingRules.Find(Request.NpcId);
	if (!Npc || !State.RecruitedNpcIds.Contains(Request.NpcId) || !Npc->OfferedNodes.Contains(Request.NodeId))
		return EWProgressionResult::Unavailable;
	return Rules.CanPurchase(State, Request.NodeId);
}

EWProgressionResult UWPlayerProgression::TryTrain(AWTrainingNpc* Source, const FWTrainingRequest& Request)
{
	if (bTransaction)
		return EWProgressionResult::Busy;
	const auto Status = CanTrain(Source, Request);
	if (Status != EWProgressionResult::Accepted)
		return Status;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	// 도메인 자격과 순수 구매 규칙을 모두 통과한 사본만 저장한다.
	const auto Result = Rules.Purchase(Candidate, Request.NodeId);
	return Result == EWProgressionResult::Accepted ? Commit(Candidate) : Result;
}

EWProgressionResult UWPlayerProgression::TryEquip(const FWLearnedSkillDrag& Request, EWAbilitySlot TargetSlot)
{
	if (!CanEditLoadout())
		return EWProgressionResult::Unavailable;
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
	if (!bReady || !CanEditLoadout())
		return EWProgressionResult::Unavailable;
	if (Request.OwnerId != OwnerId || Request.Revision != Revision)
		return EWProgressionResult::StaleRequest;
	auto Candidate = State;
	return LoadoutRules.PlaceBasic(Candidate, Request.NodeId, Target);
}

EWProgressionResult UWPlayerProgression::TryPlaceSkill(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar)
{
	if (!bReady || bTransaction || !CanEditLoadout())
		return bTransaction ? EWProgressionResult::Busy : EWProgressionResult::Unavailable;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	if (Request.OwnerId != OwnerId || Request.Revision != Revision)
		return EWProgressionResult::StaleRequest;
	const auto Result = LoadoutRules.PlaceBasic(Candidate, Request.NodeId, Target);
	if (Result != EWProgressionResult::Accepted)
		return Result;
	if (State.CircleNodes.OrderIndependentCompareEqual(Candidate.CircleNodes) &&
		State.HotbarNodes.OrderIndependentCompareEqual(Candidate.HotbarNodes))
		return EWProgressionResult::Accepted;
	return Commit(Candidate);
}

FWSkillTreeBenefits UWPlayerProgression::GetBenefits() const
{
	auto Benefits = bReady ? Rules.GetBenefits(State) : FWSkillTreeBenefits();
	if (bReady)
		for (const auto& Entry : LoadoutRules.GetBasicSkills())
			if (Entry.Value.AllowedCharacterTypes.IsEmpty())
				Benefits.AbilitiesByNode.Add(Entry.Key, Entry.Value.AbilityClass.LoadSynchronous());
	return Benefits;
}

bool UWPlayerProgression::CanEditLoadout() const
{
	const auto* Player = GetLocalPlayer();
	const UWorld* World = Player ? Player->GetWorld() : nullptr;
	const auto* PC = Player && World ? Player->GetPlayerController(const_cast<UWorld*>(World)) : nullptr;
	// 입력·위젯 상태를 신뢰하지 않는다. 미션 준비/연출/진행/결과 모두 기본형 변경을 거부한다.
	return bReady && World && World->GetAuthGameMode<AWFireStationGameMode>() && PC && PC->GetPawn();
}

EWProgressionResult UWPlayerProgression::TryChooseBasic(FGuid RequestOwner, int64 RequestRevision, FName BasicId, FName Target)
{
	FWLearnedSkillDrag Request;
	Request.OwnerId = RequestOwner;
	Request.Revision = RequestRevision;
	Request.NodeId = BasicId;
	return TryPlaceSkill(Request, Target, LoadoutRules.GetHotbar().Contains(Target));
}

EWProgressionResult UWPlayerProgression::TryRewardSuccess(const FWMissionResult& Result, int64 BaseAmount, int64& GrantedAmount,
	const TMap<FName, int64>& RecoveredMaterials, const TSet<FName>& RescuedNpcIds)
{
	GrantedAmount = 0;
	if (!bReady)
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	if (!TrainingRules.ValidateNpcIds(RescuedNpcIds) || !CraftingRules.ValidateMaterials(RecoveredMaterials) || !Result.bSucceeded || Result.RequiredObjectives <= 0 || Result.CompletedObjectives != Result.RequiredObjectives)
		return EWProgressionResult::InvalidReward;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	if (const auto* Existing = State.RewardReceipts.Find(Result.AttemptId);
		Existing && (!Existing->RecoveredMaterials.OrderIndependentCompareEqual(RecoveredMaterials) ||
			Existing->RescuedNpcIds.Difference(RescuedNpcIds).Num() || RescuedNpcIds.Difference(Existing->RescuedNpcIds).Num()))
		return EWProgressionResult::InvalidReward;
	if (!State.RewardReceipts.Contains(Result.AttemptId))
	{
		TSet<FName> Verified;
		const auto* Mission = GetWorld() ? GetWorld()->GetAuthGameMode<AWMissionGameMode>() : nullptr;
		// 합류가 있는 새 영수증은 실제 등록 구조·현재 성공 시도의 증명이 필요하다.
		if ((Mission && (!Mission->GetRescuedNpcsForSuccess(Result, Verified) ||
			Verified.Difference(RescuedNpcIds).Num() || RescuedNpcIds.Difference(Verified).Num())) ||
			(!Mission && !RescuedNpcIds.IsEmpty()))
			return EWProgressionResult::InvalidReward;
	}
	const auto Status = Rules.Reward(Candidate, Result.AttemptId, Result.MissionId, BaseAmount, GrantedAmount);
	if (Status != EWProgressionResult::Accepted)
		return Status;
	Candidate.RewardReceipts[Result.AttemptId].RecoveredMaterials = RecoveredMaterials;
	Candidate.RewardReceipts[Result.AttemptId].RescuedNpcIds = RescuedNpcIds;
	const auto Saved = Commit(Candidate);
	if (Saved != EWProgressionResult::Accepted)
		GrantedAmount = 0;
	return Saved;
}

bool UWPlayerProgression::HasPendingMaterials() const
{
	for (const auto& Entry : State.RewardReceipts)
		if (!Entry.Value.bMaterialsSettled && !Entry.Value.RecoveredMaterials.IsEmpty())
			return true;
	return false;
}

bool UWPlayerProgression::HasPendingSettlement() const
{
	if (HasPendingMaterials())
		return true;
	for (const auto& Entry : State.RewardReceipts)
		if (!Entry.Value.bNpcsSettled && !Entry.Value.RescuedNpcIds.IsEmpty())
			return true;
	return false;
}

EWProgressionResult UWPlayerProgression::TrySettleMaterials()
{
	if (!CanEditLoadout())
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	if (!HasPendingSettlement())
		return EWProgressionResult::AlreadyRewarded;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	for (auto& Entry : Candidate.RewardReceipts)
	{
		auto& Receipt = Entry.Value;
		if (!Receipt.bNpcsSettled)
		{
			Candidate.RecruitedNpcIds.Append(Receipt.RescuedNpcIds);
			Receipt.bNpcsSettled = true;
		}
		if (Receipt.bMaterialsSettled)
			continue;
		for (const auto& Material : Receipt.RecoveredMaterials)
		{
			auto& Count = Candidate.RuneMaterials.FindOrAdd(Material.Key);
			if (Count > MAX_int64 - Material.Value)
				return EWProgressionResult::Overflow;
			Count += Material.Value;
		}
		Receipt.bMaterialsSettled = true;
	}
	// 지급과 소비를 한 저장으로 확정하므로 실패/재실행/반복 정산에서 중복 지급되지 않는다.
	return Commit(Candidate);
}

EWProgressionResult UWPlayerProgression::TryCraftRune(FGuid RequestOwner, int64 RequestRevision, FName RecipeId)
{
	if (!CanEditLoadout())
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	if (RequestOwner != OwnerId || RequestRevision != Revision)
		return EWProgressionResult::StaleRequest;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = CraftingRules.Craft(Candidate, RecipeId);
	return Result == EWProgressionResult::Accepted ? Commit(Candidate) : Result;
}

EWProgressionResult UWPlayerProgression::TryMovePermanentRune(FGuid RequestOwner, int64 RequestRevision,
	FGuid ItemId, FName Source, FName Target)
{
	if (!CanEditLoadout())
		return EWProgressionResult::Unavailable;
	if (bTransaction)
		return EWProgressionResult::Busy;
	if (RequestOwner != OwnerId || RequestRevision != Revision)
		return EWProgressionResult::StaleRequest;
	TGuardValue<bool> Guard(bTransaction, true);
	auto Candidate = State;
	const auto Result = CraftingRules.Move(Candidate, ItemId, Source, Target);
	return Result == EWProgressionResult::Accepted ? Commit(Candidate) : Result;
}
