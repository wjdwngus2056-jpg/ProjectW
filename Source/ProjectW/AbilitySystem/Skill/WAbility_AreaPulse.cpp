// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_AreaPulse.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Area, "Skill.Type.Area");

namespace
{
	FVector GetAreaCenter(const FWAbilityContext& Context)
	{
		// 범위 스킬의 시야 검사 시작점이 표면 내부로 들어가지 않게 띄운다.
		return Context.AimLocation + Context.AimSurfaceNormal * 3.0;
	}
}

UWAbility_AreaPulse::UWAbility_AreaPulse()
{
	AbilityId = TEXT("PrototypeAreaPulse");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	AbilityTags.AddTag(TAG_WSkill_Type_Area);
	SupportedModifierFeatures.AddTag(WSkillFeatureTags::Suppression);
	BaseCooldownSeconds = 3;
}

TArray<EWAbilityStat> UWAbility_AreaPulse::GetSupportedStats() const
{
	return { EWAbilityStat::CooldownSeconds, EWAbilityStat::Damage, EWAbilityStat::Suppression,
		EWAbilityStat::Range, EWAbilityStat::Radius };
}

bool UWAbility_AreaPulse::SupportsMissionVariant(const FWSpellVariantDefinition& Definition) const
{
	return !Definition.Homing.bEnabled && Definition.Area.IsValid();
}

bool UWAbility_AreaPulse::ConfigureMissionVariant(const FWSpellVariantDefinition& Definition)
{
	if (!Super::ConfigureMissionVariant(Definition))
		return false;
	Pattern = Definition.Area.bEnabled ? Definition.Area : FWAreaPulseSettings();
	return true;
}

bool UWAbility_AreaPulse::SupportsMissionUpgrade(const FWSpellUpgradeDefinition& Definition) const
{
	// 완료 보너스와 중심부 보너스는 해당 동작을 가진 확정 형태에만 허용한다.
	return Definition.Area.IsValid() &&
		(Definition.Area.CompletionStatusSeconds == 0 || Pattern.PulseCount >= 3 && Pattern.SlowReduction > 0) &&
		(Definition.Area.CenterDamageRatio == 0 || Pattern.PullDuration > 0);
}

bool UWAbility_AreaPulse::CanActivateCustom(const FWAbilityContext& Context) const
{
	const AActor* Owner = GetAbilityOwner();
	const FVector Center = GetAreaCenter(Context);
	return IsValid(Owner) && Context.bHasAimLocation && !Context.AimLocation.ContainsNaN() && !Center.ContainsNaN() &&
		FMath::IsFinite(Damage) && Damage >= 0 && FMath::IsFinite(Radius) && Radius > 0 &&
		FMath::IsFinite(SuppressionPower) && SuppressionPower >= 0 && Pattern.IsValid() &&
		FMath::IsFinite(AdditionalIgnitionProbability) && AdditionalIgnitionProbability >= 0 && AdditionalIgnitionProbability <= 1 &&
		FMath::IsFinite(MaxRange) && MaxRange > 0 && GetExecutionStat(EWAbilityStat::Radius, Radius) > 0 &&
		FMath::Abs(Center.Z - Owner->GetActorLocation().Z) <= 100 &&
		FVector::DistSquared(Owner->GetActorLocation(), Center) <= FMath::Square(GetExecutionStat(EWAbilityStat::Range, MaxRange)) &&
		WCombatQueries::HasClearPath(Owner, Center, Context.TargetActor.Get());
}

void UWAbility_AreaPulse::OnActivate(const FWAbilityContext& Context)
{
	if (!CommitAbility(Context.ExecutionId))
		return;
	// 위치·수치·강화를 한 번 복사한다. 유지 입력이나 이후 보상은 진행 중 타격을 바꾸지 않는다.
	ExecutionCenter = GetAreaCenter(Context);
	ExecutionPattern = Pattern;
	ExecutionUpgrade = FWAreaPulseUpgrade();
	if (const auto* Upgrade = CastChecked<UWSkillComponent>(GetOuter())->FindMissionUpgrade(AbilityId))
		ExecutionUpgrade = Upgrade->Area;
	ExecutionRadius = GetExecutionStat(EWAbilityStat::Radius, Radius);
	ExecutionDamage = GetExecutionStat(EWAbilityStat::Damage, Damage);
	ExecutionSuppression = GetExecutionStat(EWAbilityStat::Suppression, SuppressionPower);
	ExecutionWetGroundSeconds = UWLearnedSkillsComponent::ReadBenefits(GetAbilityOwner()).WetGroundSeconds;
	TargetHits.Empty();
	PulsesApplied = 0;
	LastAdvanceAt = GetWorld()->GetTimeSeconds();
	NextPulseAt = LastAdvanceAt + ExecutionPattern.PullDuration;
	if (ExecutionPattern.PullDuration <= 0)
		ApplyPulse(Context.ExecutionId);
	if (IsCommittedExecution(Context.ExecutionId))
	{
		FTimerHandle Timer;
		GetWorld()->GetTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &ThisClass::Advance, Context.ExecutionId), 1.f / 60, true);
	}
}

bool UWAbility_AreaPulse::HasImpactSight(const UPrimitiveComponent* Surface, UWStatusPart* Fire) const
{
	if (!IsValid(Surface) || !IsValid(Surface->GetOwner()))
		return false;
	const AActor* Target = Surface->GetOwner();
	const FVector End = Fire ? (Fire->HasExplicitSurface() ? Fire->GetSurfaceBounds().GetClosestPointTo(ExecutionCenter) :
		WFirePropagation::GetSurfacePoint(Target)) : Target->GetActorLocation();
	FHitResult Block;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(WAreaImpact), false, GetAbilityOwner());
	return !GetWorld()->LineTraceSingleByChannel(Block, ExecutionCenter, End, ECC_Visibility, Query) ||
		(Fire && Fire->HasExplicitSurface() ? Block.GetComponent() == Surface : Block.GetActor() == Target);
}

void UWAbility_AreaPulse::Advance(uint64 ExecutionId)
{
	if (!IsCommittedExecution(ExecutionId))
		return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (PulsesApplied == 0 && ExecutionPattern.PullDuration > 0)
		PullTargets(ExecutionId, FMath::Max(0.0, FMath::Min(Now, NextPulseAt) - LastAdvanceAt));
	if (!IsCommittedExecution(ExecutionId))
		return;
	LastAdvanceAt = Now;
	// 렌더링 프레임 수와 무관한 정해진 타격 횟수다. 늦은 콜백도 새 시전에는 영향을 주지 않는다.
	while (IsCommittedExecution(ExecutionId) && Now + UE_KINDA_SMALL_NUMBER >= NextPulseAt)
		ApplyPulse(ExecutionId);
}

void UWAbility_AreaPulse::PullTargets(uint64 ExecutionId, float DeltaSeconds)
{
	if (DeltaSeconds <= 0)
		return;
	const FVector Center = ExecutionCenter;
	const FWAreaPulseSettings Settings = ExecutionPattern;
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ExecutionRadius), FCollisionQueryParams(SCENE_QUERY_STAT(WAreaPull), false, GetAbilityOwner()));
	TSet<AActor*> Visited;
	for (const auto& Hit : Hits)
	{
		if (!IsCommittedExecution(ExecutionId))
			return;
		auto* Character = Cast<ACharacter>(Hit.GetActor());
		if (!Character || Visited.Contains(Character) || !WCombatQueries::IsLivingHostile(GetAbilityOwner(), Character) ||
			!HasImpactSight(Hit.GetComponent(), nullptr))
			continue;
		Visited.Add(Character);
		auto* Move = Cast<UWStatusCharacterMovement>(Character->GetCharacterMovement());
		const FVector Offset = (Center - Character->GetActorLocation()) * FVector(1, 1, 0);
		const float Distance = Offset.Size();
		const float Travel = FMath::Min(Settings.PullSpeed * DeltaSeconds, FMath::Max(0.f, Distance - Settings.PullStopDistance));
		if (Move && Travel > 0)
		{
			FHitResult Block;
			Move->MoveExternal(Offset.GetSafeNormal() * Travel, Block);
		}
	}
	DrawDebugSphere(GetWorld(), Center, ExecutionRadius, 24, FColor::Blue, false, 0.04f, 0, 1);
}

void UWAbility_AreaPulse::ApplyPulse(uint64 ExecutionId)
{
	if (!IsCommittedExecution(ExecutionId))
		return;
	// 상태/피해 알림에서 동기 취소될 수 있으므로 이번 타격의 값과 중복 기록을 먼저 확정한다.
	++PulsesApplied;
	NextPulseAt += ExecutionPattern.PulseInterval;
	const FVector Center = ExecutionCenter;
	const float HitRadius = ExecutionRadius;
	const float HitDamage = ExecutionDamage;
	const float HitSuppression = ExecutionSuppression;
	const float WetGround = ExecutionWetGroundSeconds;
	const FWAreaPulseSettings Settings = ExecutionPattern;
	const FWAreaPulseUpgrade Upgrade = ExecutionUpgrade;
	AActor* Owner = GetAbilityOwner();
	const auto* Pawn = Cast<APawn>(Owner);
	const FWFireIgnitionChance Ignition = WFirePropagation::MakeSkillIgnitionChance(Owner, AdditionalIgnitionProbability);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(HitRadius),
		FCollisionQueryParams(SCENE_QUERY_STAT(WAreaPulse), false, Owner));
	TSet<AActor*> DamagedActors;
	TSet<UWStatusPart*> AppliedSurfaces;
	for (const auto& Hit : Hits)
	{
		if (!IsCommittedExecution(ExecutionId))
			return;
		AActor* Target = Hit.GetActor();
		auto* Fire = IsValid(Target) ? UWStatusPart::FindForSurface(Hit.GetComponent()) : nullptr;
		const bool bHostile = WCombatQueries::IsLivingHostile(Owner, Target);
		if (!IsValid(Target) || (!bHostile && !Fire) || !HasImpactSight(Hit.GetComponent(), Fire))
			continue;
		const bool bFirstHostile = bHostile && !DamagedActors.Contains(Target);
		int32 HitCount = 0;
		if (bFirstHostile)
		{
			DamagedActors.Add(Target);
			HitCount = ++TargetHits.FindOrAdd(Target);
		}
		if (Fire && !AppliedSurfaces.Contains(Fire))
		{
			AppliedSurfaces.Add(Fire);
			// 물 접촉은 기존 부위의 젖음 축적/진압 경로를 함께 사용한다.
			Fire->TryApplySkillSuppression(AbilityTags, HitSuppression, WetGround);
			if (!IsCommittedExecution(ExecutionId))
				return;
			Fire->TryApplySkillIgnition(AbilityTags, Ignition);
		}
		if (!IsCommittedExecution(ExecutionId))
			return;
		if (!bFirstHostile)
			continue;
		const bool bCompleted = HitCount == Settings.PulseCount && Settings.PulseCount >= 3;
		const float BonusSeconds = bCompleted ? Upgrade.CompletionStatusSeconds : 0;
		if (auto* Status = Target->FindComponentByClass<UWStatusEffectComponent>(); Status && Settings.SlowReduction > 0)
			Status->RefreshSlow(Owner, AbilityId, Settings.SlowReduction, Settings.SlowDuration + BonusSeconds);
		if (!IsCommittedExecution(ExecutionId))
			return;
		if (Fire && BonusSeconds > 0 && Fire->IsActive(Settings.WetStatusId))
		{
			const auto* Status = Target->FindComponentByClass<UWStatusEffectComponent>();
			if (const auto* Wet = Status ? Status->FindDefinition(Settings.WetStatusId) : nullptr)
				Fire->RefreshStatus(Settings.WetStatusId, Owner, -1, FMath::Min(Wet->MaximumDuration, Wet->Duration + BonusSeconds));
		}
		if (!IsCommittedExecution(ExecutionId))
			return;
		const bool bCenter = FVector::DistSquared2D(Center, Target->GetActorLocation()) <= FMath::Square(HitRadius * Upgrade.CenterRadiusRatio);
		UGameplayStatics::ApplyDamage(Target, HitDamage * (1 + (bCenter ? Upgrade.CenterDamageRatio : 0)),
			Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
	}
	if (!IsCommittedExecution(ExecutionId))
		return;
	DrawDebugSphere(GetWorld(), Center, HitRadius, 24, FColor::Cyan, false, 0.2f, 0, 2);
	if (Upgrade.CenterDamageRatio > 0)
		DrawDebugSphere(GetWorld(), Center, HitRadius * Upgrade.CenterRadiusRatio, 24, FColor::Yellow, false, 0.3f, 0, 2);
	if (PulsesApplied >= Settings.PulseCount)
		EndAbility(ExecutionId);
}

void UWAbility_AreaPulse::OnEnd(bool bCancelled)
{
	// 공통 부모가 객체 바인딩 타이머를 제거한다. 대상 카운트/강화/위치 사본도 시전마다 비운다.
	TargetHits.Empty();
	ExecutionPattern = FWAreaPulseSettings();
	ExecutionUpgrade = FWAreaPulseUpgrade();
	ExecutionCenter = FVector::ZeroVector;
	ExecutionRadius = ExecutionDamage = ExecutionSuppression = ExecutionWetGroundSeconds = 0;
	LastAdvanceAt = NextPulseAt = 0;
	PulsesApplied = 0;
}
