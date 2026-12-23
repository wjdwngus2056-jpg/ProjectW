// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WSkillComponent.h"
#include "DrawDebugHelpers.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Items/Data/WItemDefinition.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"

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
	if (bLoadoutLocked)
		return false;
	if (!HasBegunPlay() || bEndingPlay || bCancelling || !AbilityClass || AbilityClass->HasAnyClassFlags(CLASS_Abstract))
		return false;
	const UWAbility* Definition = AbilityClass.GetDefaultObject();
	if (!Definition->IsDefinitionValid() || Definition->GetAllowedSlot() != Slot)
		return false;
	for (const UWAbility* Ability : AdditionalAbilities)
		if (Ability->GetAbilityId() == Definition->GetAbilityId())
			return false;
	UWAbility* Previous = EquippedAbilities.FindRef(Slot);
	if (Previous && Previous->GetClass() == AbilityClass)
		return true;
	if (!MissionAbilities.IsEmpty())
		return false;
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
	UtilityAbilities.Empty();
	AdditionalAbilities.Empty();
	MissionAbilities.Empty();
	AttackTelegraphs.Empty();
	OnAttackTelegraphChanged.Clear();
	OnLoadoutChanged.Clear();
	OnMissionSpellEnhanced.Clear();
	CooldownEndTimes.Empty();
	CooldownDurations.Empty();
	Super::EndPlay(EndPlayReason);
}

UWAbility* UWSkillComponent::GetEquippedAbility(EWAbilitySlot Slot) const
{
	const TObjectPtr<UWAbility>* Ability = EquippedAbilities.Find(Slot);
	// 슬롯 조회도 실제 실행 형태를 돌려준다. AI 거리 힌트·UI가 기본형 클래스에 고정되지 않는다.
	return Ability ? FindAbility((*Ability)->GetAbilityId()) : nullptr;
}

FWAbilityRequestResult UWSkillComponent::TryActivateSlot(EWAbilitySlot Slot, const FVector& AimDirection)
{
	FWAbilityContext Request;
	Request.AimDirection = AimDirection;
	return TryActivateSlot(Slot, Request);
}

FWAbilityRequestResult UWSkillComponent::TryActivateSlot(EWAbilitySlot Slot, const FWAbilityContext& Request)
{
	UWAbility* Base = GetEquippedAbility(Slot);
	return ActivateInstance(Base ? FindAbility(Base->GetAbilityId()) : nullptr, Request);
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
	// 이동 실행의 준비·돌진·회복 동안 다른 스킬 요청이 이동 소유권을 겹쳐 잡지 않게 한다.
	const auto* Movement = GetOwner()->FindComponentByClass<UWStatusCharacterMovement>();
	if (Movement && Movement->HasActionMovement())
	{
		return { EWAbilityRequestStatus::AlreadyActive, 0 };
	}
	if (GetWorld()->GetTimeSeconds() < ActionRecoveryUntil)
		return { EWAbilityRequestStatus::Unavailable, 0 };
	// 선택 당시 진행 중이던 원본 실행이 끝날 때까지 새 형태의 중첩 활성화를 막는다.
	const UWAbility* Base = FindBaseAbility(Ability->GetAbilityId());
	if (Base && Base != Ability && Base->GetState() != EWAbilityState::Idle)
		return { EWAbilityRequestStatus::AlreadyActive, 0 };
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
		ReleaseInstance(Ability->GetAbilityId(), ExecutionId);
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
	for (const auto& Entry : UtilityAbilities)
		Abilities.AddUnique(Entry.Value);
	for (UWAbility* Ability : AdditionalAbilities)
		Abilities.AddUnique(Ability);
	for (const auto& Entry : MissionAbilities)
		Abilities.AddUnique(Entry.Value);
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

float UWSkillComponent::GetCooldownDuration(FName AbilityId) const
{
	const float* Duration = CooldownDurations.Find(AbilityId);
	return Duration && GetCooldownRemaining(AbilityId) > 0.0f ? *Duration : 0.0f;
}

EWAbilityRequestStatus UWSkillComponent::CanUseAbility(const UWAbility& Ability) const
{
	// 입력·AI 요청뿐 아니라 예고 후 커밋에서도 소유자의 생존을 다시 검사한다.
	const auto* Health = GetOwner() ? GetOwner()->FindComponentByClass<UWHealthComponent>() : nullptr;

	if (Health && Health->IsDead())
		return EWAbilityRequestStatus::Unavailable;

	if (!bSkillsEnabled || bCancelling || bEndingPlay || !HasBegunPlay() || !GetWorld() ||
		!IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed() ||
		!OwnsAbility(Ability))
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
		// UI가 기본값이나 첫 관측 잔량으로 총시간을 추정하지 않게 같은 커밋 값을 기록한다.
		CooldownDurations.Add(Ability.AbilityId, Duration);
	}
}

void UWSkillComponent::BeginActionRecovery(float Seconds)
{
	if (GetWorld() && FMath::IsFinite(Seconds) && Seconds > 0)
		ActionRecoveryUntil = FMath::Max(ActionRecoveryUntil, GetWorld()->GetTimeSeconds() + Seconds);
}

UWAbility* UWSkillComponent::FindAbility(FName AbilityId) const
{
	if (const auto* Variant = MissionAbilities.Find(AbilityId))
		return Variant->Get();
	return FindBaseAbility(AbilityId);
}

UWAbility* UWSkillComponent::FindBaseAbility(FName AbilityId) const
{
	for (const auto& Entry : UtilityAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Value;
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
	for (const auto& Entry : UtilityAbilities)
		if (Entry.Value->GetState() != EWAbilityState::Idle)
			return true;
	for (const auto& Entry : MissionAbilities)
		if (Entry.Value->GetState() != EWAbilityState::Idle)
			return true;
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
	ReleaseInstance(AbilityId, ExecutionId);
}

UWAbility* UWSkillComponent::FindAbilityInCircle(FName CircleId) const
{
	if (const auto* Ability = CircleAbilities.Find(CircleId))
		return FindAbility((*Ability)->GetAbilityId());
	// 이전 AI 슬롯 구성도 현재 런타임 관계를 사용한다. 정의의 고정 AbilityIds로 추정하지 않는다.
	for (const auto& Entry : EquippedAbilities)
		if (Entry.Value && FindCircleForAbility(Entry.Value->GetAbilityId()) == CircleId)
			return FindAbility(Entry.Value->GetAbilityId());
	return nullptr;
}

bool UWSkillComponent::ApplyCircleLoadout(const TMap<FName, TSubclassOf<UWAbility>>& Classes,
	const TMap<FName, TSubclassOf<UWAbility>>& Utilities)
{
	if (!HasBegunPlay() || bEndingPlay || bCancelling)
		return false;
	TMap<FName, TObjectPtr<UWAbility>> Prepared;
	TMap<FName, TObjectPtr<UWAbility>> PreparedUtilities;
	TSet<FName> Ids;
	bool bChanged = Classes.Num() != CircleAbilities.Num() || Utilities.Num() != UtilityAbilities.Num() || !EquippedAbilities.IsEmpty();
	for (const auto& Entry : Utilities)
	{
		const UWAbility* Definition = Entry.Value ? Entry.Value.GetDefaultObject() : nullptr;
		if (Entry.Key.IsNone() || !Definition || Entry.Value->HasAnyClassFlags(CLASS_Abstract) ||
			!Definition->IsDefinitionValid() || Ids.Contains(Definition->GetAbilityId()))
			return false;
		Ids.Add(Definition->GetAbilityId());
		// 써클 밖 병법도 같은 소유자의 추가 스킬과 실행 ID를 중복 소유하지 않는다.
		for (const UWAbility* Additional : AdditionalAbilities)
			if (Additional->GetAbilityId() == Definition->GetAbilityId())
				return false;
		UWAbility* Instance = FindBaseAbility(Definition->GetAbilityId());
		if (!Instance || Instance->GetClass() != Entry.Value)
			Instance = NewObject<UWAbility>(this, Entry.Value);
		PreparedUtilities.Add(Entry.Key, Instance);
		bChanged |= UtilityAbilities.FindRef(Entry.Key) != Instance;
	}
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
		UWAbility* Instance = FindBaseAbility(Definition->GetAbilityId());
		if (!Instance || Instance->GetClass() != Entry.Value)
			Instance = NewObject<UWAbility>(this, Entry.Value);
		Prepared.Add(Entry.Key, Instance);
		bChanged |= CircleAbilities.FindRef(Entry.Key) != Instance;
	}
	if (!bChanged)
		return true;
	// 미션 중에는 원래 기본형과 써클 관계를 유지한다. 동일 구성의 진행 갱신은 위에서 허용한다.
	if (bLoadoutLocked || !MissionAbilities.IsEmpty())
		return false;
	// 이동한 인스턴스는 그대로 둔다. 해제/교체된 실행만 취소하며 쿨다운은 지우지 않는다.
	TGuardValue<bool> Guard(bCancelling, true);
	TArray<TObjectPtr<UWAbility>> Previous;
	CircleAbilities.GenerateValueArray(Previous);
	for (const auto& Entry : UtilityAbilities)
		Previous.AddUnique(Entry.Value);
	for (const auto& Entry : EquippedAbilities)
		Previous.AddUnique(Entry.Value);
	for (UWAbility* Ability : Previous)
		if (!Prepared.FindKey(Ability) && !PreparedUtilities.FindKey(Ability))
			Ability->CancelAbility(Ability->GetActiveExecutionId());
	if (bEndingPlay || !IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed())
		return false;
	EquippedAbilities.Empty();
	CircleAbilities = MoveTemp(Prepared);
	UtilityAbilities = MoveTemp(PreparedUtilities);
	OnLoadoutChanged.Broadcast();
	return true;
}

bool UWSkillComponent::OwnsAbility(const UWAbility& Ability) const
{
	return FindBaseAbility(Ability.GetAbilityId()) == &Ability || MissionAbilities.FindRef(Ability.GetAbilityId()) == &Ability;
}

void UWSkillComponent::ReleaseInstance(FName AbilityId, uint64 ExecutionId)
{
	// 입력 해제는 시작했던 실행 ID로 전달한다. 선택 전 실행의 해제를 새 인스턴스에만 보내지 않는다.
	if (auto* Base = FindBaseAbility(AbilityId))
		Base->ReleaseAbility(ExecutionId);
	if (UWAbility* Variant = MissionAbilities.FindRef(AbilityId))
		Variant->ReleaseAbility(ExecutionId);
}

bool UWSkillComponent::CanApplyMissionVariant(const FWSpellVariantDefinition& Definition) const
{
	if (!HasBegunPlay() || !bSkillsEnabled || bEndingPlay || bCancelling || MissionAbilities.Contains(Definition.BaseAbilityId) ||
		!Definition.Homing.IsValid() || Definition.DisplayName.IsEmpty() || Definition.Description.IsEmpty() ||
		(!Definition.Homing.bEnabled && Definition.ExecutionClass.IsNull() && Definition.Modifiers.IsEmpty() && !Definition.Area.bEnabled))
		return false;
	const auto* Base = FindBaseAbility(Definition.BaseAbilityId);
	if (!Base || FindCircleForAbility(Definition.BaseAbilityId).IsNone() || ResolveMissionSlot(Definition.BaseAbilityId).IsNone() ||
		MissionSpellStates.Contains(ResolveMissionSlot(Definition.BaseAbilityId)))
		return false;
	UClass* Class = Definition.ExecutionClass.IsNull() ? Base->GetClass() : Definition.ExecutionClass.LoadSynchronous();
	if (!Class || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		return false;
	const auto* Defaults = Class->GetDefaultObject<UWAbility>();
	// 정의에서 선언한 보정은 실제 수신점이 있는 실행에만 허용한다.
	if (!Defaults)
		return false;
	const auto Supported = Defaults->GetSupportedStats();
	for (const auto& Modifier : Definition.Modifiers)
		if (!Modifier.IsValid() || !Supported.Contains(Modifier.Stat))
			return false;
	return Defaults && Defaults->IsDefinitionValid() && Defaults->SupportsMissionVariant(Definition);
}

bool UWSkillComponent::ApplyMissionVariant(const FWSpellVariantDefinition& Definition, FName VariantId)
{
	if (!CanApplyMissionVariant(Definition))
		return false;
	const auto* Base = FindBaseAbility(Definition.BaseAbilityId);
	UClass* Class = Definition.ExecutionClass.IsNull() ? Base->GetClass() : Definition.ExecutionClass.LoadSynchronous();
	// 기본형은 BP 기본값만 복사한다. 진행 중 타이머·실행 상태를 복제하지 않는다.
	auto* Prepared = NewObject<UWAbility>(this, Class);
	Prepared->AbilityId = Definition.BaseAbilityId;
	Prepared->AllowedSlot = Base->AllowedSlot;
	if (!Prepared->ConfigureMissionVariant(Definition))
		return false;
	MissionAbilities.Add(Definition.BaseAbilityId, Prepared);
	FWMissionSpellState State;
	State.BaseAbilityId = Definition.BaseAbilityId;
	State.CircleId = FindCircleForAbility(Definition.BaseAbilityId);
	State.VariantId = VariantId;
	MissionSpellStates.Add(ResolveMissionSlot(Definition.BaseAbilityId), State);
	UE_LOG(LogWSkills, Log, TEXT("MissionVariant applied base=%s class=%s cooldownRemaining=%.3f"),
		*Definition.BaseAbilityId.ToString(), *GetNameSafe(Class), GetCooldownRemaining(Definition.BaseAbilityId));
	OnLoadoutChanged.Broadcast();
	OnMissionSpellEnhanced.Broadcast(ResolveMissionSlot(Definition.BaseAbilityId));
	return true;
}

void UWSkillComponent::ClearMissionVariants()
{
	// 미션 종료가 먼저 전체 실행을 취소한다. 독립 호출도 변주 타이머/빔을 남기지 않는다.
	TGuardValue<bool> Guard(bCancelling, true);
	for (const auto& Entry : MissionAbilities)
		Entry.Value->CancelAbility(Entry.Value->GetActiveExecutionId());
	const bool bChanged = !MissionAbilities.IsEmpty();
	MissionAbilities.Empty();
	MissionSpellStates.Empty();
	WAbilityHitEffects::ClearSource(GetOwner());
	if (bChanged)
		OnLoadoutChanged.Broadcast();
}

FName UWSkillComponent::ResolveMissionSlot(FName BaseAbilityId) const
{
	const auto* Table = GetDefault<UWLoadoutSettings>()->BasicSkillTable.LoadSynchronous();
	if (!Table || Table->GetRowStruct() != FWBasicSkillDefinition::StaticStruct())
		return NAME_None;
	// 카탈로그 행 ID와 실행 Ability ID는 다를 수 있다. 기본형 실행 정의의 관계로 찾는다.
	for (FName Id : Table->GetRowNames())
	{
		const auto* Row = Table->FindRow<FWBasicSkillDefinition>(Id, TEXT("MissionSlot"));
		const UClass* Class = Row->AbilityClass.LoadSynchronous();
		if (Row->bUsesCircle && Class && Class->GetDefaultObject<UWAbility>()->GetAbilityId() == BaseAbilityId)
			return Row->HotbarSlotId;
	}
	return NAME_None;
}

bool UWSkillComponent::CanApplyMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const
{
	const auto* State = MissionSpellStates.Find(Definition.SlotId);
	const UWAbility* Effective = MissionAbilities.FindRef(Definition.BaseAbilityId);
	if (!HasBegunPlay() || !bSkillsEnabled || bEndingPlay || bCancelling || !Effective || !State ||
		!State->UpgradeId.IsNone() || State->VariantId.IsNone() || Definition.VariantId != State->VariantId ||
		Definition.BaseAbilityId != State->BaseAbilityId || Definition.SlotId != ResolveMissionSlot(Definition.BaseAbilityId) ||
		State->CircleId != FindCircleForAbility(Definition.BaseAbilityId) || State->CircleId.IsNone() ||
		Definition.DisplayName.IsEmpty() || Definition.Description.IsEmpty() ||
		!Effective->GetAbilityTags().HasAll(Definition.RequiredTags) ||
		!Definition.Area.IsValid() || !Effective->SupportsMissionUpgrade(Definition) ||
		(Definition.Modifiers.IsEmpty() && Definition.HitEffects.IsEmpty() && Definition.ImpactCue.IsNull() && !Definition.Area.HasEffect()))
		return false;
	const auto Supported = Effective->GetSupportedStats();
	for (const auto& Modifier : Definition.Modifiers)
		if (!Modifier.IsValid() || !Supported.Contains(Modifier.Stat))
			return false;
	TSet<FName> EffectIds;
	for (const auto& Effect : Definition.HitEffects)
	{
		if (!Effect.IsValid() || EffectIds.Contains(Effect.EffectId) || !Effective->SupportsHitEffects())
			return false;
		EffectIds.Add(Effect.EffectId);
	}
	return Definition.ImpactCue.IsNull() || Effective->SupportsHitEffects();
}

bool UWSkillComponent::ApplyMissionUpgrade(FName UpgradeId, const FWSpellUpgradeDefinition& Definition)
{
	if (UpgradeId.IsNone() || !CanApplyMissionUpgrade(Definition))
		return false;
	// 진행 중 실행을 교체하지 않는다. 다음 활성화가 이 값의 사본을 가져간다.
	auto& State = MissionSpellStates.FindChecked(Definition.SlotId);
	State.UpgradeId = UpgradeId;
	State.Upgrade = Definition;
	UE_LOG(LogWSkills, Log, TEXT("MissionUpgrade chosen=%s slot=%s base=%s variant=%s"),
		*UpgradeId.ToString(), *Definition.SlotId.ToString(), *Definition.BaseAbilityId.ToString(), *Definition.VariantId.ToString());
	// 확정된 값만 구독자에게 알리며 연출의 성공 여부는 강화 결과에 영향을 주지 않는다.
	OnMissionSpellEnhanced.Broadcast(Definition.SlotId);
	return true;
}

const FWSpellUpgradeDefinition* UWSkillComponent::FindMissionUpgrade(FName BaseAbilityId) const
{
	const auto* State = MissionSpellStates.Find(ResolveMissionSlot(BaseAbilityId));
	return State && State->BaseAbilityId == BaseAbilityId && !State->UpgradeId.IsNone() ? &State->Upgrade : nullptr;
}

const FWMissionSpellState* UWSkillComponent::FindMissionSpellState(FName BaseAbilityId) const
{
	// 이전 구성이나 다른 기본형의 기록을 현재 아이콘에 붙이지 않는다.
	const auto* State = MissionSpellStates.Find(ResolveMissionSlot(BaseAbilityId));
	return State && State->BaseAbilityId == BaseAbilityId && MissionAbilities.Contains(BaseAbilityId) &&
		!State->CircleId.IsNone() && State->CircleId == FindCircleForAbility(BaseAbilityId) ? State : nullptr;
}

uint8 UWSkillComponent::GetMissionEnhancementStage(FName BaseAbilityId) const
{
	const auto* State = FindMissionSpellState(BaseAbilityId);
	return State ? (State->UpgradeId.IsNone() ? 1 : 2) : 0;
}
