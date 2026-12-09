// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_Melee.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Melee, "Skill.Type.Melee");

UWAbility_Melee::UWAbility_Melee()
{
	AbilityId = TEXT("PrototypeMelee");
	AbilityTags.AddTag(TAG_WSkill_Type_Melee);
	BaseCooldownSeconds = 1.4f;
}

bool UWAbility_Melee::CanActivateCustom(const FWAbilityContext& Context) const
{
	const AActor* Owner = GetAbilityOwner();
	const AActor* Target = Context.TargetActor.Get();
	if (!IsValid(Owner) || !FMath::IsFinite(Damage) || Damage <= 0 || !FMath::IsFinite(Reach) || Reach <= 0 ||
		!FMath::IsFinite(WindupSeconds) || WindupSeconds < 0.1f ||
		!FMath::IsFinite(HalfAngleDegrees) || HalfAngleDegrees < 1 || HalfAngleDegrees > 180 ||
		!FMath::IsFinite(KnockbackSpeed) || KnockbackSpeed < 0 ||
		!FMath::IsFinite(RecoverySeconds) || RecoverySeconds < 0)
		return false;

	// 플레이어의 방향 요청도 공통 실행을 사용한다. 지정 대상이 있는 AI의 기존 재검증은 유지한다.
	if (Context.TargetActor.IsExplicitlyNull())
		return true;
	return WCombatQueries::IsLivingHostile(Owner, Target) &&
		FVector::DistSquared(Owner->GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(Reach) &&
		WCombatQueries::HasClearPath(Owner, Target->GetActorLocation(), Target);
}

AActor* UWAbility_Melee::FindDirectionalTarget(const FWAbilityContext& Context) const
{
	AActor* Owner = GetAbilityOwner();
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Owner->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Reach),
		FCollisionQueryParams(SCENE_QUERY_STAT(WMeleeDirection), false, Owner));
	AActor* Closest = nullptr;
	double ClosestDistance = MAX_dbl;
	for (const auto& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!WCombatQueries::IsLivingHostile(Owner, Target))
			continue;
		const FVector Offset = Target->GetActorLocation() - Owner->GetActorLocation();
		const double Distance = Offset.SizeSquared();
		if (Distance > FMath::Square(Reach) || Distance >= ClosestDistance ||
			FVector::DotProduct(Offset.GetSafeNormal2D(), Context.AimDirection.GetSafeNormal2D()) < FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees)) ||
			!WCombatQueries::HasClearPath(Owner, Target->GetActorLocation(), Target))
			continue;
		Closest = Target;
		ClosestDistance = Distance;
	}
	return Closest;
}

void UWAbility_Melee::OnActivate(const FWAbilityContext& Context)
{
	// 테스트용 예고 부채꼴. 예고 뒤 방향을 갱신하지 않아 이동으로 피할 수 있다.
	AActor* Owner = GetAbilityOwner();
	Training = UWLearnedSkillsComponent::ReadBenefits(Owner);
	DrawDebugCone(GetWorld(), Owner->GetActorLocation(), Context.AimDirection, Reach,
		FMath::DegreesToRadians(HalfAngleDegrees), PI / 12, 16, FColor::Orange, false, WindupSeconds, 0, 2);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateUObject(this, &ThisClass::Strike, Context), WindupSeconds, false);
}

void UWAbility_Melee::Strike(FWAbilityContext Context)
{
	// 실행 ID와 생존·거리·벽을 커밋에서 다시 검증하고 예고 방향 안에 남은 대상만 한 번 타격한다.
	AActor* Owner = GetAbilityOwner();
	AActor* Target = Context.TargetActor.Get();

	const bool bDirectional = Context.TargetActor.IsExplicitlyNull();
	if (!IsValid(Owner) || (!bDirectional && !IsValid(Target)))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	TSet<AActor*> Targets;
	if (bHitAll)
	{
		TArray<FOverlapResult> Hits;
		GetWorld()->OverlapMultiByObjectType(Hits, Owner->GetActorLocation(), FQuat::Identity,
			FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Reach),
			FCollisionQueryParams(SCENE_QUERY_STAT(WMeleeSweep), false, Owner));
		for (const auto& Hit : Hits)
			if (AActor* Candidate = Hit.GetActor(); WCombatQueries::IsLivingHostile(Owner, Candidate) &&
				FVector::DistSquared(Owner->GetActorLocation(), Candidate->GetActorLocation()) <= FMath::Square(Reach) &&
				FVector::DotProduct((Candidate->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D(),
				Context.AimDirection.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees)) &&
				WCombatQueries::HasClearPath(Owner, Candidate->GetActorLocation(), Candidate))
				Targets.Add(Candidate);
	}
	else
	{
		if (bDirectional)
			Target = FindDirectionalTarget(Context);
		if (Target && FVector::DotProduct((Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D(),
			Context.AimDirection.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees)))
			Targets.Add(Target);
	}
	// 빗나감도 커밋·회복 시간을 소비한다. 공용 커밋이 오래된 실행 ID와 AI 대상 조건을 재검증한다.
	if (!CommitAbility(Context.ExecutionId))
		return;

	const auto* Pawn = Cast<APawn>(Owner);
	auto* Learned = Owner->FindComponentByClass<UWLearnedSkillsComponent>();
	const float Multiplier = Learned ? Learned->GetComboMultiplier(AbilityId, Training) : 1;
	bool bHit = false;
	for (AActor* Victim : Targets)
	{
		if (!IsCommittedExecution(Context.ExecutionId) || !IsValid(Victim))
			break;
		auto* Health = Victim->FindComponentByClass<UWHealthComponent>();
		const float Before = Health->GetHealth();
		UGameplayStatics::ApplyDamage(Victim, Damage * Multiplier, Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
		if (Health->GetHealth() >= Before)
			continue;
		bHit = true;
		if (KnockbackSpeed > 0)
		{
			const FVector Push = (Victim->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D() * KnockbackSpeed;
			if (auto* Character = Cast<ACharacter>(Victim))
				Character->LaunchCharacter(Push, true, false);
			else
				Victim->AddActorWorldOffset(Push * 0.1f, true);
		}
		DrawDebugLine(GetWorld(), Owner->GetActorLocation(), Victim->GetActorLocation(), FColor::Red, false, 0.2f, 0, 4);
	}
	if (Learned)
		Learned->RecordMeleeResult(AbilityId, bHit, Multiplier > 1);
	const float Recovery = RecoverySeconds * (KnockbackSpeed > 0 ? 1 - Training.RecoveryReduction : 1);
	if (auto* Skills = Owner->FindComponentByClass<UWSkillComponent>(); Skills && IsCommittedExecution(Context.ExecutionId))
		Skills->BeginActionRecovery(Recovery);
	if (Recovery > 0 && IsCommittedExecution(Context.ExecutionId))
	{
		FTimerHandle Timer;
		GetWorld()->GetTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &ThisClass::FinishRecovery, Context.ExecutionId), Recovery, false);
	}
	else
		EndAbility(Context.ExecutionId);
}

void UWAbility_Melee::FinishRecovery(uint64 ExecutionId)
{
	EndAbility(ExecutionId);
}
