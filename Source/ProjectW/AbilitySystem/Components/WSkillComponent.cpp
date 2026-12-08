// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WSkillComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Items/Data/WItemDefinition.h"

UWSkillComponent::UWSkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWSkillComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeSlot(EWAbilitySlot::BasicAttack, BasicAbilityClass);
	InitializeSlot(EWAbilitySlot::SpecialAttack, SpecialAbilityClass);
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
	if (Request.AimDirection.ContainsNaN() || (Request.bHasAimLocation &&
		(Request.AimLocation.ContainsNaN() || Request.AimSurfaceNormal.ContainsNaN())))
	{
		return { EWAbilityRequestStatus::InvalidAim, 0 };
	}

	const FVector Direction = Request.AimDirection.GetSafeNormal();
	if (Direction.ContainsNaN() || Direction.IsNearlyZero())
	{
		return { EWAbilityRequestStatus::InvalidAim, 0 };
	}

	// 0은 무효 식별자입니다. 거절된 요청의 ID도 다시 사용하지 않습니다.
	if (++LastExecutionId == 0)
	{
		++LastExecutionId;
	}
	FWAbilityContext Context = Request;
	Context.ExecutionId = LastExecutionId;
	Context.AimDirection = Direction;
	Context.AimSurfaceNormal = Request.bHasAimLocation ? Request.AimSurfaceNormal.GetSafeNormal() : FVector::ZeroVector;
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

UWAbility* UWSkillComponent::FindAbility(FName AbilityId) const
{
	for (const auto& Entry : CircleAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Value;
	for (const auto& Entry : EquippedAbilities)
		if (Entry.Value->GetAbilityId() == AbilityId)
			return Entry.Value;
	return nullptr;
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
