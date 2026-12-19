// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMovementStatusComponent.h"
#include "WStatusEffectComponent.h"
#include "GameFramework/Character.h"

float UWStatusCharacterMovement::GetMaxSpeed() const
{
	const auto* Status = GetOwner() ? GetOwner()->FindComponentByClass<UWStatusEffectComponent>() : nullptr;
	return Super::GetMaxSpeed() * (Status ? Status->GetSpeedMultiplier() : 1);
}

bool UWStatusCharacterMovement::BeginActionMovement(UObject* Source, uint64 ExecutionId)
{
	const auto* Status = GetOwner()->FindComponentByClass<UWStatusEffectComponent>();
	if (!IsValid(Source) || ExecutionId == 0 || HasActionMovement() || !IsMovingOnGround() ||
		!IsActive() || !HasValidData() || (Status && Status->GetSpeedMultiplier() <= UE_KINDA_SMALL_NUMBER))
	{
		return false;
	}

	PreviousActionMode = MovementMode;
	ActionSource = Source;
	ActionExecutionId = ExecutionId;
	StopMovementImmediately();
	ConsumeInputVector();
	SetMovementMode(MOVE_Custom, ActionCustomMode);
	return OwnsActionMovement(Source, ExecutionId);
}

bool UWStatusCharacterMovement::OwnsActionMovement(const UObject* Source, uint64 ExecutionId) const
{
	return ActionSource.Get() == Source && ExecutionId != 0 && ActionExecutionId == ExecutionId &&
		MovementMode == MOVE_Custom && CustomMovementMode == ActionCustomMode;
}

bool UWStatusCharacterMovement::MoveAction(const UObject* Source, uint64 ExecutionId, const FVector& Delta, FHitResult& Hit)
{
	if (!OwnsActionMovement(Source, ExecutionId) || Delta.ContainsNaN() || !UpdatedComponent)
	{
		return false;
	}

	// 루트 캡슐의 첫 차단점까지만 이동한다. 미끄러짐·순간이동으로 고정 예고 영역을 벗어나지 않는다.
	MoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, &Hit);
	return true;
}

void UWStatusCharacterMovement::EndActionMovement(const UObject* Source, uint64 ExecutionId)
{
	if (ActionSource.Get() != Source || ActionExecutionId != ExecutionId)
	{
		return;
	}

	const bool bRestore = OwnsActionMovement(Source, ExecutionId);
	ActionSource.Reset();
	ActionExecutionId = 0;
	if (bRestore)
	{
		StopMovementImmediately();
		ConsumeInputVector();
		SetMovementMode(PreviousActionMode);
		bForceNextFloorCheck = true;
	}
}

bool UWStatusCharacterMovement::MoveExternal(const FVector& Delta, FHitResult& Hit)
{
	if (!IsActive() || !HasValidData() || !UpdatedComponent || HasActionMovement() || !IsMovingOnGround() ||
		Delta.ContainsNaN() || !FMath::IsNearlyZero(Delta.Z) || GetMaxSpeed() <= UE_KINDA_SMALL_NUMBER)
		return false;

	// 당기는 방향 끝에 보행 바닥이 있어야 한다. 낭떠러지나 다른 층으로 밀어내지 않는다.
	FFindFloorResult Floor;
	FindFloor(UpdatedComponent->GetComponentLocation() + Delta, Floor, false);
	if (!Floor.IsWalkableFloor() || Floor.FloorDist > MaxStepHeight)
		return false;
	return MoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, &Hit);
}

void UWStatusCharacterMovement::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (CustomMovementMode == ActionCustomMode && ActionExecutionId != 0)
	{
		// 상태 컴포넌트의 틱은 유지한다. 외부 LaunchCharacter는 엔진의 Falling 전이로 실행 소유권을 끊는다.
		if (!ActionSource.IsValid())
		{
			ActionExecutionId = 0;
			SetMovementMode(PreviousActionMode);
		}
		return;
	}
	Super::PhysCustom(DeltaTime, Iterations);
}

void UWStatusCharacterMovement::PhysicsRotation(float DeltaTime)
{
	if (!HasActionMovement())
	{
		Super::PhysicsRotation(DeltaTime);
	}
}
