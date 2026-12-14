// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_Charge.h"

#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

UWAbility_Charge::UWAbility_Charge()
{
	AbilityId = TEXT("Charge");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 3.4f;
}

bool UWAbility_Charge::CanActivateCustom(const FWAbilityContext& Context) const
{
	const auto* Character = Cast<ACharacter>(GetAbilityOwner());
	const auto* Move = Character ? Cast<UWStatusCharacterMovement>(Character->GetCharacterMovement()) : nullptr;
	const auto* Effects = Character ? Character->FindComponentByClass<UWStatusEffectComponent>() : nullptr;
	return Move && Move->IsActive() &&
		(Move->OwnsActionMovement(this, Context.ExecutionId) || (!Move->HasActionMovement() && Move->IsMovingOnGround())) &&
		(!Effects || Effects->GetSpeedMultiplier() > UE_KINDA_SMALL_NUMBER) &&
		FMath::IsFinite(WindupSeconds) && WindupSeconds > 0 && FMath::IsFinite(Distance) && Distance > 0 &&
		FMath::IsFinite(Speed) && Speed > 0 && FMath::IsFinite(UseRange) && UseRange > 0 &&
		FMath::IsFinite(HitHalfWidth) && HitHalfWidth > 0 && FMath::IsFinite(HitHalfHeight) && HitHalfHeight > 0 &&
		FMath::IsFinite(Damage) && Damage >= 0 && FMath::IsFinite(RecoverySeconds) && RecoverySeconds >= 0 &&
		!Context.AimDirection.GetSafeNormal2D().IsNearlyZero();
}

void UWAbility_Charge::OnActivate(const FWAbilityContext& Context)
{
	auto* Character = CastChecked<ACharacter>(GetAbilityOwner());
	Movement = CastChecked<UWStatusCharacterMovement>(Character->GetCharacterMovement());
	if (!Movement->BeginActionMovement(this, Context.ExecutionId))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}
	Status = Character->FindComponentByClass<UWStatusEffectComponent>();
	if (Status.IsValid())
	{
		Status->OnStatusChanged.AddUObject(this, &ThisClass::HandleStatusChanged);
	}

	// 준비 이후 목표를 다시 읽지 않는다. 원점과 방향, 지지면과 충돌로 자른 최대 경로를 함께 고정한다.
	Start = Character->GetActorLocation();
	Direction = Context.AimDirection.GetSafeNormal2D();
	Character->SetActorRotation(Direction.Rotation());
	TravelDistance = FindTravelDistance();
	Travelled = 0;
	HitActors.Reset();
	Phase = EPhase::Windup;
	LastAdvanceAt = GetWorld()->GetTimeSeconds();
	PhaseEndsAt = LastAdvanceAt + WindupSeconds;
	Footprint.Shape = EWAttackShape::Box;
	Footprint.Rotation = Direction.Rotation();
	Footprint.Origin = Start + Direction * (TravelDistance * 0.5f);
	Footprint.Origin.Z = Start.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3;
	Footprint.Extent = FVector(TravelDistance * 0.5f + HitHalfWidth, HitHalfWidth, HitHalfHeight);
	FWAttackTelegraph Preview;
	Preview.Footprint = Footprint;
	Preview.ActivatesAt = PhaseEndsAt;
	Preview.EndsAt = PhaseEndsAt + TravelDistance / Speed;
	const int32 PreviewId = BeginAttackTelegraph(Preview);
	if (GetActiveExecutionId() != Context.ExecutionId || GetState() != EWAbilityState::Preparing)
	{
		return;
	}
	// 예고 구독자가 동기 취소/재시전을 요청해도 이전 호출이 새 예고 ID를 덮어쓰지 않는다.
	TelegraphId = PreviewId;

	// 객체 바인딩 타이머는 공통 종료에서 제거된다. 반복 콜백도 실행 ID로 이전 시전을 거부한다.
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer,
		FTimerDelegate::CreateUObject(this, &ThisClass::Advance, Context.ExecutionId), 1.f / 60, true);
	UE_LOG(LogWSkills, Log, TEXT("Charge Preparing execution=%llu start=%s direction=%s distance=%.1f"),
		Context.ExecutionId, *Start.ToString(), *Direction.ToString(), TravelDistance);
}

bool UWAbility_Charge::HasMovementControl() const
{
	return Movement.IsValid() && Movement->OwnsActionMovement(this, GetActiveExecutionId()) &&
		(!Status.IsValid() || Status->GetSpeedMultiplier() > UE_KINDA_SMALL_NUMBER);
}

bool UWAbility_Charge::HasGround(const FVector& Position) const
{
	const auto* Character = CastChecked<ACharacter>(GetAbilityOwner());
	const float Feet = Position.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WChargeGround), false, Character);
	// 보행 높이에서 짧게 지지면을 확인한다. 지붕이나 낭떠러지 아래의 먼 바닥을 통행 면으로 고르지 않는다.
	return GetWorld()->LineTraceSingleByObjectType(Ground, FVector(Position.X, Position.Y, Feet + 12),
		FVector(Position.X, Position.Y, Feet - 18), FCollisionObjectQueryParams(ECC_WorldStatic), Params) &&
		Movement.IsValid() && Movement->IsWalkable(Ground);
}

float UWAbility_Charge::FindTravelDistance() const
{
	const auto* Character = CastChecked<ACharacter>(GetAbilityOwner());
	float Result = Distance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WChargePreview), false, Character);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult Wall;
	if (GetWorld()->SweepSingleByObjectType(Wall, Start, Start + Direction * Result, FQuat::Identity,
		Objects, Character->GetCapsuleComponent()->GetCollisionShape(), Params))
	{
		Result = FMath::Max(0.f, Result * Wall.Time - 2.f);
	}

	// NavMesh가 있는 실제 미션에서는 직선 통행 경계도 자른다. 경로 우회로 예고를 휘지 않는다.
	if (auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		Navigation && Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
	{
		FVector Block;
		if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Start, Start + Direction * Result, Block, {}, Character->GetController()))
		{
			Result = FMath::Min(Result, FMath::Max(0.f, float(FVector::DotProduct(Block - Start, Direction)) - 2.f));
		}
	}
	for (float Along = 0; Along <= Result; Along += 20)
	{
		if (!HasGround(Start + Direction * Along))
		{
			return FMath::Max(0.f, Along - 20);
		}
	}
	return HasGround(Start + Direction * Result) ? Result : FMath::Max(0.f, Result - 20);
}

void UWAbility_Charge::Advance(uint64 ExecutionId)
{
	if (ExecutionId != GetActiveExecutionId() || Phase == EPhase::Idle)
	{
		return;
	}
	const FVector Expected = Start + Direction * Travelled;
	if (!HasMovementControl() || !GetAbilityOwner()->GetActorLocation().Equals(Expected, 3))
	{
		// 빙결·외부 넉백·이동 모드 교체는 경로를 재조준하지 않고 취소한다. 피해/상태 수명은 건드리지 않는다.
		CancelAbility(ExecutionId);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Phase == EPhase::Windup)
	{
		if (Now < PhaseEndsAt)
		{
			return;
		}
		if (!CommitAbility(ExecutionId))
		{
			return;
		}
		Phase = EPhase::Moving;
		LastAdvanceAt = Now;
		ActivateAttackTelegraph(TelegraphId);
		if (!IsCommittedExecution(ExecutionId))
		{
			return;
		}
		DamageSegment(ExecutionId, Start, Start);
		return;
	}
	if (Phase == EPhase::Recovery)
	{
		if (Now >= PhaseEndsAt)
		{
			EndAbility(ExecutionId);
		}
		return;
	}

	// 긴 프레임도 짧은 이동·접촉 구간으로 나눠 새 장애물·지지면과 회피 후 실제 위치를 검사한다.
	float Remaining = FMath::Min(TravelDistance - Travelled, float(Now - LastAdvanceAt) * Speed);
	LastAdvanceAt = Now;
	while (Remaining > UE_KINDA_SMALL_NUMBER && IsCommittedExecution(ExecutionId) && Phase == EPhase::Moving)
	{
		const float Step = FMath::Min(Remaining, 20.f);
		const FVector From = GetAbilityOwner()->GetActorLocation();
		if (!HasGround(From + Direction * Step))
		{
			BeginRecovery(ExecutionId);
			return;
		}
		FHitResult Hit;
		if (!Movement->MoveAction(this, ExecutionId, Direction * Step, Hit))
		{
			CancelAbility(ExecutionId);
			return;
		}
		if (!IsCommittedExecution(ExecutionId))
		{
			return;
		}
		const FVector To = GetAbilityOwner()->GetActorLocation();
		Travelled += FVector::Distance(From, To);
		DamageSegment(ExecutionId, From, To);
		if (!IsCommittedExecution(ExecutionId))
		{
			return;
		}
		if (Hit.bBlockingHit || Hit.bStartPenetrating || Travelled >= TravelDistance - 0.1f)
		{
			BeginRecovery(ExecutionId);
			return;
		}
		Remaining -= Step;
	}
	if (TravelDistance <= Travelled + UE_KINDA_SMALL_NUMBER)
	{
		BeginRecovery(ExecutionId);
	}
}

void UWAbility_Charge::DamageSegment(uint64 ExecutionId, const FVector& From, const FVector& To)
{
	FWAttackFootprint Contact = Footprint;
	Contact.Origin = (From + To) * 0.5;
	Contact.Origin.Z = Footprint.Origin.Z;
	Contact.Extent.X = FVector::Distance(From, To) * 0.5f + HitHalfWidth;
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Contact.Origin, Contact.Rotation.Quaternion(),
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeBox(Contact.Extent),
		FCollisionQueryParams(SCENE_QUERY_STAT(WChargeDamage), false, GetAbilityOwner()));
	for (const auto& Hit : Hits)
	{
		if (!IsCommittedExecution(ExecutionId) || Phase != EPhase::Moving)
		{
			return;
		}
		AActor* Target = Hit.GetActor();
		if (!WCombatQueries::IsLivingHostile(GetAbilityOwner(), Target) || HitActors.Contains(Target) ||
			!Contact.ContainsActorCenter(Target->GetActorLocation()) ||
			!Footprint.ContainsActorCenter(Target->GetActorLocation()) ||
			!WCombatQueries::HasClearPath(GetAbilityOwner(), Target->GetActorLocation(), Target))
		{
			continue;
		}
		// 피해 알림의 재진입 전에 기록해 복수 캡슐과 다음 이동 구간에도 한 번만 적용한다.
		HitActors.Add(Target);
		const auto* Pawn = CastChecked<APawn>(GetAbilityOwner());
		UGameplayStatics::ApplyDamage(Target, Damage, Pawn->GetController(), GetAbilityOwner(), nullptr);
	}
}

void UWAbility_Charge::BeginRecovery(uint64 ExecutionId)
{
	if (!IsCommittedExecution(ExecutionId))
	{
		return;
	}
	Phase = EPhase::Recovery;
	PhaseEndsAt = GetWorld()->GetTimeSeconds() + RecoverySeconds;
	FinishAttackTelegraphs();
	UE_LOG(LogWSkills, Log, TEXT("Charge Recovery execution=%llu travelled=%.1f hits=%d seconds=%.2f"),
		ExecutionId, Travelled, HitActors.Num(), RecoverySeconds);
	if (RecoverySeconds <= 0)
	{
		EndAbility(ExecutionId);
	}
}

void UWAbility_Charge::HandleStatusChanged(FName PartId, FName StatusId, bool bActive)
{
	if (Status.IsValid() && Status->GetSpeedMultiplier() <= UE_KINDA_SMALL_NUMBER)
	{
		CancelAbility(GetActiveExecutionId());
	}
}

void UWAbility_Charge::OnEnd(bool bCancelled)
{
	if (Status.IsValid())
	{
		Status->OnStatusChanged.RemoveAll(this);
	}
	if (Movement.IsValid())
	{
		Movement->EndActionMovement(this, GetActiveExecutionId());
	}
	UE_LOG(LogWSkills, Log, TEXT("Charge Cleared execution=%llu cancelled=%d"), GetActiveExecutionId(), bCancelled);
	Movement.Reset();
	Status.Reset();
	HitActors.Reset();
	Start = FVector::ZeroVector;
	Direction = FVector::ForwardVector;
	Footprint = FWAttackFootprint();
	TravelDistance = Travelled = 0;
	LastAdvanceAt = PhaseEndsAt = 0;
	TelegraphId = 0;
	Phase = EPhase::Idle;
}
