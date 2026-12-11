// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WAbility_WaterBlast.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Beam, "Skill.Type.Beam");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Cast_Channeling, "Skill.Cast.Channeling");

UWAbility_WaterBlast::UWAbility_WaterBlast()
{
	AbilityId = TEXT("WaterBlast");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	AbilityTags.AddTag(TAG_WSkill_Type_Beam);
	AbilityTags.AddTag(TAG_WSkill_Cast_Channeling);
	AbilityTags.AddTag(WSkillElementTags::Water);
	SupportedModifierFeatures.AddTag(WSkillFeatureTags::Suppression);
	BaseCooldownSeconds = 3.0f;
}

bool UWAbility_WaterBlast::CanActivateCustom(const FWAbilityContext& Context) const
{
	return IsValid(GetAbilityOwner()) &&
		FMath::IsFinite(MaxRange) && MaxRange >= 1.0f &&
		FMath::IsFinite(DamagePerSecond) && DamagePerSecond >= 0.0f &&
		FMath::IsFinite(SuppressionPerSecond) && SuppressionPerSecond >= 0.0f &&
		FMath::IsFinite(EffectInterval) && EffectInterval >= 0.01f;
}

void UWAbility_WaterBlast::OnActivate(const FWAbilityContext& Context)
{
	if (!CommitAbility(Context.ExecutionId))
	{
		return;
	}

	UWorld* World = GetWorld();
	LastSampleTime = World->GetTimeSeconds();
	Training = UWLearnedSkillsComponent::ReadBenefits(GetAbilityOwner());
	UE_LOG(LogWSkills, Log, TEXT("WaterBlast suppression snapshot Base=%.2f Final=%.2f per-second"),
		SuppressionPerSecond, GetExecutionStat(EWAbilityStat::Suppression, SuppressionPerSecond));
	StopTime = Context.MaxHoldSeconds > 0.0f ? LastSampleTime + Context.MaxHoldSeconds : TNumericLimits<double>::Max();
	UpdateChannel(Context.ExecutionId, false);
	if (IsCommittedExecution(Context.ExecutionId))
	{
		// 프레임 누락을 한꺼번에 재생하지 않고 실제 게임 시간으로 접촉 시간을 누적한다.
		constexpr float AimInterval = 1.0f / 30.0f;
		FTimerManagerTimerParameters Timing;
		Timing.bLoop = true;
		Timing.bMaxOncePerFrame = true;
		FTimerHandle Timer;
		World->GetTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &ThisClass::UpdateChannel, Context.ExecutionId, false), AimInterval, Timing);
	}
}

void UWAbility_WaterBlast::UpdateChannel(uint64 ExecutionId, bool bReleased)
{
	FWAbilityAim Aim;
	AActor* Owner = GetAbilityOwner();
	UWorld* World = GetWorld();
	if (!IsValid(Owner) || !World || !ReadExecutionAim(ExecutionId, Aim))
	{
		CancelAbility(ExecutionId);
		return;
	}

	const AActor* Target = Aim.TargetActor.Get();
	const auto* TargetHealth = Target ? Target->FindComponentByClass<UWHealthComponent>() : nullptr;
	if ((!Aim.TargetActor.IsExplicitlyNull() && !Target) || (TargetHealth && TargetHealth->IsDead()))
	{
		EndAbility(ExecutionId);
		return;
	}

	const float ExecutionRange = GetExecutionStat(EWAbilityStat::Range, MaxRange);
	const FVector Origin = Owner->GetActorLocation();
	FVector Offset = Aim.AimDirection * ExecutionRange;
	if (Aim.bHasAimLocation)
	{
		Offset = Aim.AimLocation - Origin;
	}
	else if (Target)
	{
		Offset = Target->GetTargetLocation(Owner) - Origin;
	}

	const FVector Direction = Offset.GetSafeNormal();
	const double Distance = FMath::Min(Offset.Size(), static_cast<double>(ExecutionRange));
	FHitResult Hit;
	if (Distance > UE_KINDA_SMALL_NUMBER)
	{
		// 표면에서 광선이 끝날 때 수치 오차로 명중을 누락하지 않도록 사거리 안에서만 끝을 조금 연장한다.
		const double ProbeDistance = FMath::Min(Distance + 1.0, static_cast<double>(ExecutionRange));
		World->LineTraceSingleByChannel(Hit, Origin, Origin + Direction * ProbeDistance, WCollisionChannels::SkillProjectile,
			FCollisionQueryParams(SCENE_QUERY_STAT(WWaterBlast), false, Owner),
			FCollisionResponseParams(WCollisionChannels::SkillHitResponses()));
	}

	if (!bReleased)
	{
		const FVector End = Hit.bBlockingHit ? Hit.ImpactPoint : Origin + Direction * Distance;
		if (bCueStarted)
		{
			BeamCue.Update(Origin, End);
		}
		else
		{
			BeamCue.Start(Owner, ChannelCue, Origin, End);
			bCueStarted = true;
		}
	}

	const double Now = World->GetTimeSeconds();
	const double SampleTime = FMath::Min(Now, StopTime);
	const bool bFinished = bReleased || Now >= StopTime;
	AActor* Contact = Hit.bBlockingHit ? Hit.GetActor() : nullptr;
	if (FocusedFire.IsValid() && FocusedFire.Get() != UWFireStateComponent::FindForSurface(Hit.GetComponent()))
	{
		// 같은 Actor 안의 다른 부위나 비가연성 표면에 닿아도 연속 집중을 끊는다.
		FocusedFire.Reset();
		FocusSeconds = 0;
		ContactSeconds = 0;
	}
	if (Contact && LastContact.Get() == Contact)
	{
		ContactSeconds += FMath::Max(0.0, SampleTime - LastSampleTime);
		if (ContactSeconds >= EffectInterval || bFinished)
		{
			const float Seconds = static_cast<float>(ContactSeconds);
			ContactSeconds = 0.0;
			ApplyContact(ExecutionId, Hit, Direction, Seconds);
		}
	}
	else
	{
		// 새 표면이나 벽에 이전 대상의 접촉 시간을 넘기지 않는다.
		LastContact = Contact;
		UpgradeContact.Reset();
		UpgradeContactSeconds.Empty();
		ContactSeconds = 0.0;
		FocusedFire.Reset();
		FocusSeconds = 0;
	}

	if (IsCommittedExecution(ExecutionId))
	{
		LastSampleTime = SampleTime;
		if (bFinished)
		{
			EndAbility(ExecutionId);
		}
	}
}

void UWAbility_WaterBlast::ApplyContact(uint64 ExecutionId, const FHitResult& Hit, const FVector& Direction, float Seconds)
{
	AActor* Contact = Hit.GetActor();
	AActor* Owner = GetAbilityOwner();
	if (Seconds <= 0.0f || !IsValid(Contact) || !IsValid(Owner))
	{
		return;
	}

	const auto Effects = GetExecutionHitEffects();
	const float SuppressionRate = GetExecutionStat(EWAbilityStat::Suppression, SuppressionPerSecond);
	const auto* ContactHealth = Contact->FindComponentByClass<UWHealthComponent>();
	const bool bEnemyHit = WCombatQueries::IsLivingHostile(Owner, Contact) && ContactHealth->CanReceiveSupport();

	if (auto* Fire = UWFireStateComponent::FindForSurface(Hit.GetComponent()))
	{
		// Actor가 같아도 다른 가연성 부위라면 물길 집중을 처음부터 계산한다.
		if (FocusedFire.Get() != Fire)
			FocusSeconds = 0;
		FocusedFire = Fire;
		FocusSeconds += Seconds;
		const float Multiplier = 1 + FMath::Min(Training.FocusMaximumBonus, FocusSeconds * Training.FocusGainPerSecond);
		// 강화석의 초당값은 활성화 스냅샷, 물길 집중은 기존 접촉 수명으로 누적한다.
		const float Rate = SuppressionRate * Multiplier;
		Fire->TryApplySkillSuppression(AbilityTags, Rate * Seconds);
	}
	else
	{
		FocusedFire.Reset();
		FocusSeconds = 0;
	}

	// 진압 알림에서 실행이 취소됐다면 피해와 부가 효과도 더 적용하지 않는다.
	if (!IsCommittedExecution(ExecutionId))
		return;
	if (DamagePerSecond > 0.0f && bEnemyHit)
	{
		const auto* Pawn = Cast<APawn>(Owner);
		UGameplayStatics::ApplyPointDamage(Contact, GetExecutionStat(EWAbilityStat::Damage, DamagePerSecond) * Seconds, Direction, Hit,
			Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
		WAbilityCue::PlayBurst(Owner, GetExecutionImpactCue(FDataTableRowHandle()), Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}
	if (!IsCommittedExecution(ExecutionId))
		return;

	// 환경도 같은 접촉 간격으로 처리한다. 조준 틱마다 범위 진압을 만들지 않는다.
	if (UpgradeContact.Get() != Hit.GetComponent())
	{
		UpgradeContact = Hit.GetComponent();
		UpgradeContactSeconds.Empty();
	}
	const WAbilityHitEffects::FImpactContext Impact { AbilityTags, SuppressionRate, bEnemyHit };
	for (const auto& Effect : Effects)
	{
		if (!IsCommittedExecution(ExecutionId))
			break;
		float& Accumulated = UpgradeContactSeconds.FindOrAdd(Effect.EffectId);
		Accumulated += Seconds;
		if (Accumulated + UE_KINDA_SMALL_NUMBER >= Effect.ContactInterval)
		{
			const float Elapsed = Accumulated;
			Accumulated = 0;
			WAbilityHitEffects::Apply(Owner, Hit, Effect, Impact, Elapsed);
		}
	}
}

void UWAbility_WaterBlast::OnInputReleased(uint64 ExecutionId)
{
	// 마지막 유효 접촉까지 정산하고 타이머와 연출은 공통 종료 경로에서 정리한다.
	UpdateChannel(ExecutionId, true);
}

void UWAbility_WaterBlast::OnEnd(bool bCancelled)
{
	BeamCue.Stop();
	bCueStarted = false;
	LastContact.Reset();
	ContactSeconds = 0.0;
	FocusedFire.Reset();
	FocusSeconds = 0;
	Training = FWSkillTreeBenefits();
	UpgradeContact.Reset();
	UpgradeContactSeconds.Empty();
}
