// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WAbility.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"

bool UWAbility::IsDefinitionValid() const
{
	return !AbilityId.IsNone() && FMath::IsFinite(BaseCooldownSeconds) && BaseCooldownSeconds >= 0 &&
		(AllowedSlot == EWAbilitySlot::BasicAttack || AllowedSlot == EWAbilitySlot::SpecialAttack);
}

bool UWAbility::ConfigureMissionVariant(const FWSpellVariantDefinition& Definition)
{
	// 유도를 지원하지 않는 실행에 설정을 조용히 버리지 않고 잘못된 데이터를 거부한다.
	if (State != EWAbilityState::Idle || !SupportsMissionVariant(Definition))
		return false;
	VariantModifiers = Definition.Modifiers;
	return true;
}

bool UWAbility::SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const
{
	return !Definition.Homing.bEnabled && !Definition.Area.bEnabled;
}

bool UWAbility::SupportsMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const
{
	return !Definition.Area.HasEffect();
}

UWorld* UWAbility::GetWorld() const
{
	const UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter());
	return IsValid(Skills) ? Skills->GetWorld() : nullptr;
}

EWAbilityRequestStatus UWAbility::TryActivate(const FWAbilityContext& Context)
{
	if (State != EWAbilityState::Idle)
	{
		return EWAbilityRequestStatus::AlreadyActive;
	}
	const UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter());
	if (!IsValid(Skills) || Context.ExecutionId == 0)
	{
		return EWAbilityRequestStatus::Unavailable;
	}
	const EWAbilityRequestStatus Status = Skills->CanUseAbility(*this);
	if (Status != EWAbilityRequestStatus::Accepted)
	{
		return Status;
	}
	// CDO와 진행 중 실행을 수정하지 않고 이번 실행만 같은 써클의 지원 가능한 장착 효과를 복사한다.
	const auto* Inventory = GetAbilityOwner()->FindComponentByClass<UWInventoryComponent>();
	ExecutionModifiers = Inventory ? Inventory->GetStatModifiers(AbilityId, AbilityTags, GetSupportedStats(), SupportedModifierFeatures) : TArray<FWAbilityStatModifier>();
	ExecutionModifiers.Append(VariantModifiers);
	if (const auto* Upgrade = Skills->FindMissionUpgrade(AbilityId))
	{
		ExecutionModifiers.Append(Upgrade->Modifiers);
		ExecutionHitEffects = Upgrade->HitEffects;
		ExecutionImpactCue = Upgrade->ImpactCue;
	}
	// 영역의 사거리 등 사용 조건도 이번 시전과 같은 최종값으로 검사한다.
	if (!CanActivateCustom(Context))
	{
		ExecutionModifiers.Empty();
		ExecutionHitEffects.Empty();
		ExecutionImpactCue = FDataTableRowHandle();
		return EWAbilityRequestStatus::CustomConditionFailed;
	}
	ActiveContext = Context;
	ExecutionCooldownSeconds = GetExecutionStat(EWAbilityStat::CooldownSeconds, BaseCooldownSeconds);
	State = EWAbilityState::Preparing;
	UE_LOG(LogWSkills, Verbose, TEXT("Activate %s execution=%llu"), *AbilityId.ToString(), Context.ExecutionId);
	OnActivate(Context);
	return EWAbilityRequestStatus::Accepted;
}

void UWAbility::ReleaseAbility(uint64 ExecutionId)
{
	if (ExecutionId != 0 && ExecutionId == ActiveContext.ExecutionId &&
		(State == EWAbilityState::Preparing || State == EWAbilityState::Committed))
	{
		OnInputReleased(ExecutionId);
	}
}

void UWAbility::CancelAbility(uint64 ExecutionId)
{
	FinishAbility(ExecutionId, true);
}

void UWAbility::OnActivate(const FWAbilityContext& Context)
{
	CancelAbility(Context.ExecutionId);
}

AActor* UWAbility::GetAbilityOwner() const
{
	const UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter());
	return IsValid(Skills) ? Skills->GetOwner() : nullptr;
}

bool UWAbility::IsCommittedExecution(uint64 ExecutionId) const
{
	return ExecutionId != 0 && ExecutionId == ActiveContext.ExecutionId && State == EWAbilityState::Committed;
}

bool UWAbility::ReadExecutionAim(uint64 ExecutionId, FWAbilityAim& OutAim) const
{
	if (!IsCommittedExecution(ExecutionId))
	{
		return false;
	}

	if (!ActiveContext.AimSource.IsSet())
	{
		OutAim = ActiveContext;
		return true;
	}

	// 공급자는 조준 값만 채운다. 입력 장치나 Controller는 실행 코드에 노출되지 않는다.
	const FWReadAbilityAim Source = ActiveContext.AimSource.GetValue();
	OutAim = FWAbilityAim();
	return Source.IsBound() && Source.Execute(OutAim) && IsCommittedExecution(ExecutionId) && OutAim.Normalize();
}

bool UWAbility::CommitAbility(uint64 ExecutionId)
{
	// 같은 실행의 재커밋은 성공 상태를 돌려주되 쿨다운을 다시 시작하지 않습니다.
	if (IsCommittedExecution(ExecutionId))
	{
		return true;
	}
	if (ExecutionId == 0 || ExecutionId != ActiveContext.ExecutionId || State != EWAbilityState::Preparing)
	{
		return false;
	}
	UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter());
	if (!IsValid(Skills) || Skills->CanUseAbility(*this) != EWAbilityRequestStatus::Accepted ||
		!CanActivateCustom(ActiveContext))
	{
		CancelAbility(ExecutionId);
		return false;
	}
	Skills->StartAbilityCooldown(*this, ExecutionCooldownSeconds);
	State = EWAbilityState::Committed;
	UE_LOG(LogWSkills, Verbose, TEXT("Commit %s execution=%llu"), *AbilityId.ToString(), ExecutionId);
	return true;
}

void UWAbility::EndAbility(uint64 ExecutionId)
{
	FinishAbility(ExecutionId, false);
}

int32 UWAbility::BeginAttackTelegraph(FWAttackTelegraph Snapshot)
{
	if (State != EWAbilityState::Preparing && State != EWAbilityState::Committed)
	{
		return 0;
	}
	return CastChecked<UWSkillComponent>(GetOuter())->BeginTelegraph(*this, Snapshot);
}

void UWAbility::ActivateAttackTelegraph(int32 TelegraphId)
{
	if (IsCommittedExecution(GetActiveExecutionId()))
	{
		CastChecked<UWSkillComponent>(GetOuter())->ActivateTelegraph(GetActiveExecutionId(), TelegraphId);
	}
}

void UWAbility::UpdateAttackTelegraphSubAreas(int32 TelegraphId, const TArray<FWAttackFootprint>& SubAreas)
{
	if (IsCommittedExecution(GetActiveExecutionId()))
	{
		CastChecked<UWSkillComponent>(GetOuter())->UpdateTelegraphSubAreas(GetActiveExecutionId(), TelegraphId, SubAreas);
	}
}

void UWAbility::FinishAttackTelegraphs()
{
	if (IsCommittedExecution(GetActiveExecutionId()))
	{
		CastChecked<UWSkillComponent>(GetOuter())->EndTelegraphs(GetActiveExecutionId(), false);
	}
}

void UWAbility::FinishAbility(uint64 ExecutionId, bool bCancelled)
{
	if (ExecutionId == 0 || ExecutionId != ActiveContext.ExecutionId ||
		(State != EWAbilityState::Preparing && State != EWAbilityState::Committed))
	{
		return;
	}
	// 종료 훅의 중복 종료/재진입을 먼저 차단합니다. 객체에 바인딩한 타이머도 함께 정리합니다.
	State = EWAbilityState::Ending;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	OnEnd(bCancelled);
	if (UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter()))
	{
		Skills->EndTelegraphs(ExecutionId, bCancelled);
	}
	ActiveContext = FWAbilityContext();
	ExecutionCooldownSeconds = 0.0f;
	ExecutionModifiers.Empty();
	ExecutionHitEffects.Empty();
	ExecutionImpactCue = FDataTableRowHandle();
	State = EWAbilityState::Idle;
	UE_LOG(LogWSkills, Verbose, TEXT("End %s execution=%llu cancelled=%d"),
		*AbilityId.ToString(), ExecutionId, bCancelled);
	if (UWSkillComponent* Skills = Cast<UWSkillComponent>(GetOuter()))
	{
		Skills->OnAbilityEnded.Broadcast(AbilityId, ExecutionId, bCancelled);
	}
}
