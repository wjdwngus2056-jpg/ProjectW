// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WSkillComponent.h"
#include "DrawDebugHelpers.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Items/Data/WItemDefinition.h"

UWSkillComponent::UWSkillComponent()
{
	PrimaryComponentTick.bCanEverTick = ENABLE_DRAW_DEBUG;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UWSkillComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
#if ENABLE_DRAW_DEBUG
	// 표시 옵션이 꺼져 있거나 렌더링되지 않아도 스킬의 범위·시간·피해는 그대로 처리된다.
	for (const FWAttackTelegraph& Snapshot : AttackTelegraphs)
		WAttackTelegraphDebug::Draw(GetWorld(), Snapshot);
#endif
}

void UWSkillComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeSlot(EWAbilitySlot::BasicAttack, BasicAbilityClass);
	InitializeSlot(EWAbilitySlot::SpecialAttack, SpecialAbilityClass);
	for (TSubclassOf<UWAbility> Class : AdditionalAbilityClasses)
	{
		const UWAbility* Definition = Class ? Class.GetDefaultObject() : nullptr;
		if (!Definition || Class->HasAnyClassFlags(CLASS_Abstract) || !Definition->IsDefinitionValid() || FindAbility(Definition->GetAbilityId()))
		{
			UE_LOG(LogWSkills, Error, TEXT("Invalid or duplicate additional ability: %s"), *GetNameSafe(Class));
			continue;
		}
		AdditionalAbilities.Add(NewObject<UWAbility>(this, Class));
	}
	// 기존 AI의 데이터 구성도 실행 소유자가 관계를 보유한다. 플레이어 서클 적용 시 이행된다.
	if (const auto* Table = GetDefault<UWItemSettings>()->CircleTable.LoadSynchronous())
	{
		if (Table->GetRowStruct() == FWCircleDefinition::StaticStruct())
			for (FName Id : Table->GetRowNames())
				for (FName Ability : Table->FindRow<FWCircleDefinition>(Id, TEXT("LegacyCircles"))->AbilityIds)
					LegacyCircles.Add(Ability, Id);
	}
}

void UWSkillComponent::InitializeSlot(EWAbilitySlot Slot, TSubclassOf<UWAbility> AbilityClass)
{
	if (!AbilityClass)
	{
		return;
	}
	const UWAbility* Definition = AbilityClass.GetDefaultObject();
	if (AbilityClass->HasAnyClassFlags(CLASS_Abstract) || Definition->AbilityId.IsNone() ||
		Definition->AllowedSlot != Slot || !FMath::IsFinite(Definition->BaseCooldownSeconds) ||
		Definition->BaseCooldownSeconds < 0.0f)
	{
		UE_LOG(LogWSkills, Warning, TEXT("Invalid ability definition for slot %d: %s"),
			static_cast<int32>(Slot), *AbilityClass->GetName());
		return;
	}
	for (const auto& Entry : EquippedAbilities)
	{
		if (Entry.Value->GetAbilityId() == Definition->AbilityId)
		{
			UE_LOG(LogWSkills, Warning, TEXT("Duplicate ability ID: %s"), *Definition->AbilityId.ToString());
			return;
		}
	}
	EquippedAbilities.Add(Slot, NewObject<UWAbility>(this, AbilityClass));
}

bool UWSkillComponent::TryEquipAbility(EWAbilitySlot Slot, TSubclassOf<UWAbility> AbilityClass)
{
	if (!HasBegunPlay() || bEndingPlay || bCancelling || !AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract))
		return false;
	const UWAbility* Definition = AbilityClass.GetDefaultObject();
	if (!Definition->IsDefinitionValid() || Definition->GetAllowedSlot() != Slot)
		return false;
	for (const UWAbility* Ability : AdditionalAbilities)
		if (Ability->GetAbilityId() == Definition->GetAbilityId())
			return false;
	UWAbility* Previous = GetEquippedAbility(Slot);
	if (Previous && Previous->GetClass() == AbilityClass)
		return true;
	for (const auto& Entry : EquippedAbilities)
	{
		if (Entry.Key != Slot && Entry.Value->GetAbilityId() == Definition->GetAbilityId())
			return false;
	}
	// 새 인스턴스 준비가 끝난 뒤 기존 실행을 정리한다. 종료 알림의 재진입 교체는 닫는다.
	UWAbility* Prepared = NewObject<UWAbility>(this, AbilityClass);
	TGuardValue<bool> Guard(bCancelling, true);
	if (Previous)
		Previous->CancelAbility(Previous->GetActiveExecutionId());
	if (bEndingPlay || !IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed())
		return false;
	EquippedAbilities.Add(Slot, Prepared);
	return true;
}

void UWSkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	SetSkillsEnabled(false);
	EquippedAbilities.Empty();
	CircleAbilities.Empty();
	AdditionalAbilities.Empty();
	AttackTelegraphs.Empty();
	OnAttackTelegraphChanged.Clear();
	OnLoadoutChanged.Clear();
	CooldownEndTimes.Empty();
	Super::EndPlay(EndPlayReason);
}

UWAbility* UWSkillComponent::GetEquippedAbility(EWAbilitySlot Slot) const
{
	const TObjectPtr<UWAbility>* Ability = EquippedAbilities.Find(Slot);
	return Ability ? Ability->Get() : nullptr;
}

FWAbilityRequestResult UWSkillComponent::TryActivateSlot(EWAbilitySlot Slot, const FVector& AimDirection)
{
	FWAbilityContext Request;
	Request.AimDirection = AimDirection;
	return TryActivateSlot(Slot, Request);
}

FWAbilityRequestResult UWSkillComponent::TryActivateSlot(EWAbilitySlot Slot, const FWAbilityContext& Request)
{
	return ActivateInstance(GetEquippedAbility(Slot), Request);
}

FWAbilityRequestResult UWSkillComponent::TryActivateAbility(FName AbilityId, const FWAbilityContext& Request)
{
	return ActivateInstance(FindAbility(AbilityId), Request);
}

FWAbilityRequestResult UWSkillComponent::ActivateInstance(UWAbility* Ability, const FWAbilityContext& Request)
{
	if (!bSkillsEnabled || bCancelling || bEndingPlay || !HasBegunPlay() ||
		!IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed())
	{
		return { EWAbilityRequestStatus::Unavailable, 0 };
	}
	if (!IsValid(Ability))
	{
		return { EWAbilityRequestStatus::EmptySlot, 0 };
	}
	if (GetWorld()->GetTimeSeconds() < ActionRecoveryUntil)
		return { EWAbilityRequestStatus::Unavailable, 0 };
	FWAbilityContext Context = Request;
	if (!Context.Normalize() || !FMath::IsFinite(Context.MaxHoldSeconds) || Context.MaxHoldSeconds < 0.0f)
	{
		return { EWAbilityRequestStatus::InvalidAim, 0 };
	}

	// 0은 무효 식별자입니다. 거절된 요청의 ID도 다시 사용하지 않습니다.
	if (++LastExecutionId == 0)
	{
		++LastExecutionId;
	}
	Context.ExecutionId = LastExecutionId;
	const EWAbilityRequestStatus Status = Ability->TryActivate(Context);
	UE_LOG(LogWSkills, Verbose, TEXT("Ability=%s execution=%llu result=%d"), *Ability->GetAbilityId().ToString(), Context.ExecutionId, static_cast<int32>(Status));
	return { Status, Status == EWAbilityRequestStatus::Accepted ? Context.ExecutionId : 0 };
}

void UWSkillComponent::ReleaseSlot(EWAbilitySlot Slot, uint64 ExecutionId)
{
	if (UWAbility* Ability = GetEquippedAbility(Slot))
	{
		Ability->ReleaseAbility(ExecutionId);
	}
}

void UWSkillComponent::CancelAllAbilities()
{
	if (bCancelling)
	{
		return;
	}
	TGuardValue<bool> Guard(bCancelling, true);
	// 종료 알림에서 소유자가 제거되어 슬롯 맵이 비워져도 안전하게 순회합니다.
	TArray<TObjectPtr<UWAbility>> Abilities;
	EquippedAbilities.GenerateValueArray(Abilities);
	for (const auto& Entry : CircleAbilities)
		Abilities.AddUnique(Entry.Value);
	for (UWAbility* Ability : AdditionalAbilities)
		Abilities.AddUnique(Ability);
	for (UWAbility* Ability : Abilities)
	{
		if (IsValid(Ability))
		{
			Ability->CancelAbility(Ability->GetActiveExecutionId());
		}
	}
}

void UWSkillComponent::SetSkillsEnabled(bool bEnabled)
{
	bSkillsEnabled = bEnabled;
	if (!bEnabled)
	{
		ActionRecoveryUntil = 0;
		CancelAllAbilities();
	}
}

float UWSkillComponent::GetCooldownRemaining(FName AbilityId) const
{
	const UWorld* World = GetWorld();
	const double* EndTime = CooldownEndTimes.Find(AbilityId);
	return World && EndTime ? static_cast<float>(FMath::Max(0.0, *EndTime - World->GetTimeSeconds())) : 0.0f;
}

EWAbilityRequestStatus UWSkillComponent::CanUseAbility(const UWAbility& Ability) const
{
	// 입력·AI 요청뿐 아니라 예고 후 커밋에서도 소유자의 생존을 다시 검사한다.
	const auto* Health = GetOwner() ? GetOwner()->FindComponentByClass<UWHealthComponent>() : nullptr;

	if (Health && Health->IsDead())
		return EWAbilityRequestStatus::Unavailable;

	if (!bSkillsEnabled || bCancelling || bEndingPlay || !HasBegunPlay() || !GetWorld() ||
		!IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed() ||
		FindAbility(Ability.AbilityId) != &Ability)
	{
		return EWAbilityRequestStatus::Unavailable;
	}
	if (Ability.AbilityId.IsNone() || !FMath::IsFinite(Ability.BaseCooldownSeconds) || Ability.BaseCooldownSeconds < 0.0f)
	{
		return EWAbilityRequestStatus::InvalidDefinition;
	}
	return GetCooldownRemaining(Ability.AbilityId) > 0.0f ? EWAbilityRequestStatus::Cooldown : EWAbilityRequestStatus::Accepted;
}

void UWSkillComponent::StartAbilityCooldown(const UWAbility& Ability, float Duration)
{
	if (Duration > 0.0f)
	{
		CooldownEndTimes.Add(Ability.AbilityId, GetWorld()->GetTimeSeconds() + Duration);
	}
}

void UWSkillComponent::BeginActionRecovery(float Seconds)
{
	if (GetWorld() && FMath::IsFinite(Seconds) && Seconds > 0)
		ActionRecoveryUntil = FMath::Max(ActionRecoveryUntil, GetWorld()->GetTimeSeconds() + Seconds);
}

UWAbility* UWSkillComponent::FindAbility(FName AbilityId) const
{
	for (UWAbility* Ability : AdditionalAbilities)
		if (Ability->GetAbilityId() == AbilityId)
			return Ability;
	for (const auto& Entry : CircleAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Value;
	for (const auto& Entry : EquippedAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Value;
	return nullptr;
}

bool UWSkillComponent::HasActiveAbility() const
{
	for (const auto& Entry : EquippedAbilities)
		if (Entry.Value->GetState() != EWAbilityState::Idle)
			return true;
	for (const auto& Entry : CircleAbilities)
		if (Entry.Value->GetState() != EWAbilityState::Idle)
			return true;
	for (const UWAbility* Ability : AdditionalAbilities)
		if (Ability->GetState() != EWAbilityState::Idle)
			return true;
	return false;
}

int32 UWSkillComponent::BeginTelegraph(const UWAbility& Ability, FWAttackTelegraph Snapshot)
{
	Snapshot.Source = GetOwner();
	Snapshot.AbilityId = Ability.GetAbilityId();
	Snapshot.ExecutionId = static_cast<int64>(Ability.GetActiveExecutionId());
	// 양수 ID만 발급한다. 종료된 예고의 콜백이 다음 실행을 닫지 못하게 실행 ID도 함께 검사한다.
	LastTelegraphId = LastTelegraphId == MAX_int32 ? 1 : LastTelegraphId + 1;
	Snapshot.TelegraphId = LastTelegraphId;
	Snapshot.StartedAt = GetWorld()->GetTimeSeconds();
	AttackTelegraphs.Add(Snapshot);
#if ENABLE_DRAW_DEBUG
	SetComponentTickEnabled(true);
#endif
	UE_LOG(LogWSkills, Log, TEXT("AttackTelegraph Begin ability=%s execution=%lld id=%d shape=%d origin=%s extent=%s activate=%.3f end=%.3f"),
		*Snapshot.AbilityId.ToString(), Snapshot.ExecutionId, Snapshot.TelegraphId, static_cast<int32>(Snapshot.Footprint.Shape),
		*Snapshot.Footprint.Origin.ToString(), *Snapshot.Footprint.Extent.ToString(), Snapshot.ActivatesAt, Snapshot.EndsAt);
	OnAttackTelegraphChanged.Broadcast(Snapshot);
	return Snapshot.TelegraphId;
}

void UWSkillComponent::ActivateTelegraph(uint64 ExecutionId, int32 TelegraphId)
{
	for (FWAttackTelegraph& Snapshot : AttackTelegraphs)
	{
		if (Snapshot.ExecutionId == static_cast<int64>(ExecutionId) && Snapshot.TelegraphId == TelegraphId && Snapshot.Phase == EWAttackPhase::Preparing)
		{
			Snapshot.Phase = EWAttackPhase::Active;
			const double Duration = FMath::Max(0.0, Snapshot.EndsAt - Snapshot.ActivatesAt);
			Snapshot.ActivatesAt = GetWorld()->GetTimeSeconds();
			Snapshot.EndsAt = Snapshot.ActivatesAt + Duration;
			const FWAttackTelegraph Copy = Snapshot;
			UE_LOG(LogWSkills, Log, TEXT("AttackTelegraph Active ability=%s execution=%lld id=%d"), *Copy.AbilityId.ToString(), Copy.ExecutionId, Copy.TelegraphId);
			OnAttackTelegraphChanged.Broadcast(Copy);
			return;
		}
	}
}

void UWSkillComponent::UpdateTelegraphSubAreas(uint64 ExecutionId, int32 TelegraphId, const TArray<FWAttackFootprint>& SubAreas)
{
	for (FWAttackTelegraph& Snapshot : AttackTelegraphs)
	{
		if (Snapshot.ExecutionId == static_cast<int64>(ExecutionId) && Snapshot.TelegraphId == TelegraphId && Snapshot.Phase == EWAttackPhase::Active)
		{
			Snapshot.bUsesSubAreas = true;
			Snapshot.SubAreas = SubAreas;
			const FWAttackTelegraph Copy = Snapshot;
			OnAttackTelegraphChanged.Broadcast(Copy);
			return;
		}
	}
}

void UWSkillComponent::EndTelegraphs(uint64 ExecutionId, bool bCancelled)
{
	TArray<FWAttackTelegraph> Finished;
	for (FWAttackTelegraph& Snapshot : AttackTelegraphs)
	{
		if (Snapshot.ExecutionId == static_cast<int64>(ExecutionId))
		{
			Snapshot.Phase = bCancelled ? EWAttackPhase::Cancelled : EWAttackPhase::Finished;
			Snapshot.EndsAt = GetWorld()->GetTimeSeconds();
			Finished.Add(Snapshot);
		}
	}
	// 알림 전에 제거하여 Blueprint의 재조회·재진입에서도 종료된 표시가 다시 살아나지 않는다.
	AttackTelegraphs.RemoveAll([ExecutionId](const FWAttackTelegraph& S) { return S.ExecutionId == static_cast<int64>(ExecutionId); });
	if (AttackTelegraphs.IsEmpty())
		SetComponentTickEnabled(false);
	for (const FWAttackTelegraph& Snapshot : Finished)
	{
		UE_LOG(LogWSkills, Log, TEXT("AttackTelegraph End ability=%s execution=%lld id=%d cancelled=%d"),
			*Snapshot.AbilityId.ToString(), Snapshot.ExecutionId, Snapshot.TelegraphId, bCancelled);
		OnAttackTelegraphChanged.Broadcast(Snapshot);
	}
}

FName UWSkillComponent::FindCircleForAbility(FName AbilityId) const
{
	for (const auto& Entry : CircleAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Key;
	return EquippedAbilities.IsEmpty() || !FindAbility(AbilityId) ? NAME_None : LegacyCircles.FindRef(AbilityId);
}

void UWSkillComponent::ReleaseAbility(FName AbilityId, uint64 ExecutionId)
{
	if (auto* Ability = FindAbility(AbilityId))
		Ability->ReleaseAbility(ExecutionId);
}

UWAbility* UWSkillComponent::FindAbilityInCircle(FName CircleId) const
{
	if (const auto* Ability = CircleAbilities.Find(CircleId))
		return Ability->Get();
	// 이전 AI 슬롯 구성도 현재 런타임 관계를 사용한다. 정의의 고정 AbilityIds로 추정하지 않는다.
	for (const auto& Entry : EquippedAbilities)
		if (Entry.Value && FindCircleForAbility(Entry.Value->GetAbilityId()) == CircleId)
			return Entry.Value;
	return nullptr;
}

bool UWSkillComponent::ApplyCircleLoadout(const TMap<FName, TSubclassOf<UWAbility>>& Classes)
{
	if (!HasBegunPlay() || bEndingPlay || bCancelling)
		return false;
	TMap<FName, TObjectPtr<UWAbility>> Prepared;
	TSet<FName> Ids;
	bool bChanged = Classes.Num() != CircleAbilities.Num() || !EquippedAbilities.IsEmpty();
	for (const auto& Entry : Classes)
	{
		const UWAbility* Definition = Entry.Value ? Entry.Value.GetDefaultObject() : nullptr;
		if (Entry.Key.IsNone() || !Definition || Entry.Value->HasAnyClassFlags(CLASS_Abstract) ||
			!Definition->IsDefinitionValid() || Ids.Contains(Definition->GetAbilityId()))
			return false;
		Ids.Add(Definition->GetAbilityId());
		for (const UWAbility* Additional : AdditionalAbilities)
			if (Additional->GetAbilityId() == Definition->GetAbilityId())
				return false;
		UWAbility* Instance = FindAbility(Definition->GetAbilityId());
		if (!Instance || Instance->GetClass() != Entry.Value)
			Instance = NewObject<UWAbility>(this, Entry.Value);
		Prepared.Add(Entry.Key, Instance);
		bChanged |= CircleAbilities.FindRef(Entry.Key) != Instance;
	}
	if (!bChanged)
		return true;
	// 이동한 인스턴스는 그대로 둔다. 해제/교체된 실행만 취소하며 쿨다운은 지우지 않는다.
	TGuardValue<bool> Guard(bCancelling, true);
	TArray<TObjectPtr<UWAbility>> Previous;
	CircleAbilities.GenerateValueArray(Previous);
	for (const auto& Entry : EquippedAbilities)
		Previous.AddUnique(Entry.Value);
	for (UWAbility* Ability : Previous)
		if (!Prepared.FindKey(Ability))
			Ability->CancelAbility(Ability->GetActiveExecutionId());
	if (bEndingPlay || !IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed())
		return false;
	EquippedAbilities.Empty();
	CircleAbilities = MoveTemp(Prepared);
	OnLoadoutChanged.Broadcast();
	return true;
}
