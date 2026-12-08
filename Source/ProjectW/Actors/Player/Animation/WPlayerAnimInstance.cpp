// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WPlayerAnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KismetAnimationLibrary.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"

void UWPlayerAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Owner = Cast<AWPlayerCharacter>(TryGetPawnOwner());
	CharacterMovement = Owner ? Owner->GetCharacterMovement() : nullptr;
	MovementSpeed = 0.0f;
	Direction = 0.0f;
	StandingAimRotation = FRotator::ZeroRotator;
}

void UWPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!IsValid(Owner) || !CharacterMovement)
	{
		return;
	}

	const FVector Velocity = CharacterMovement->Velocity;
	MovementSpeed = Velocity.Size2D();
	// 멈추기 직전에는 마지막 방향을 유지해 후진과 Idle 사이의 방향 튐을 막는다.
	if (MovementSpeed > 3.0f)
	{
		Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, Owner->GetActorRotation());
	}
	bIsFalling = CharacterMovement->IsFalling();
	bIsCrouching = Owner->bIsCrouched;
	bIsJumping = Owner->bPressedJump;
	UpdateStandingTurn(DeltaSeconds);
}

void UWPlayerAnimInstance::NativeUninitializeAnimation()
{
	StopStandingTurn();
	Owner = nullptr;
	CharacterMovement = nullptr;
	Super::NativeUninitializeAnimation();
}

float UWPlayerAnimInstance::ConsumeStandingTurnStep(float DeltaSeconds)
{
	const FAnimMontageInstance* Instance = StandingTurnMontage ? GetInstanceForMontage(StandingTurnMontage) : nullptr;
	if (!StandingTurnSequence || !Instance)
	{
		return 0.0f;
	}

	// 커브의 누적 각도를 써 같은 구간을 두 번 적용하거나 마지막 발 디딤을 건너뛰지 않는다.
	const float Advance = Instance->IsPlaying() ? FMath::Max(0.0f, DeltaSeconds) * Instance->GetPlayRate() : 0.0f;
	const float NextTime = FMath::Min(Instance->GetPosition() + Advance, StandingTurnSequence->GetPlayLength());
	const float NextYaw = StandingTurnSequence->EvaluateCurveData(TEXT("TurnYaw"), NextTime);
	const float Step = (NextYaw - AppliedTurnCurveYaw) * StandingTurnCurveDirection;
	AppliedTurnCurveYaw = NextYaw;
	return Step;
}

void UWPlayerAnimInstance::UpdateStandingTurn(float DeltaSeconds)
{
	const AController* Controller = Owner->GetController();
	const bool bCanTurn = Controller && !Controller->IsLookInputIgnored() && MovementSpeed < 5.0f &&
		CharacterMovement->IsMovingOnGround() && !bIsCrouching;
	const float DeltaYaw = bCanTurn
		? FMath::FindDeltaAngleDegrees(Owner->GetActorRotation().Yaw, Controller->GetControlRotation().Yaw) : 0.0f;
	const float UpperBodyYaw = FMath::Clamp(DeltaYaw, -StandingAimLimit, StandingAimLimit);
	StandingAimRotation.Yaw = FMath::FInterpTo(StandingAimRotation.Yaw, UpperBodyYaw, DeltaSeconds, 14.0f);

	if (!bCanTurn)
	{
		StopStandingTurn();
		return;
	}

	// 발을 디디는 도중에는 조준 방향이 바뀌어도 시작한 클립의 회전을 마친다.
	if (StandingTurnMontage && GetInstanceForMontage(StandingTurnMontage))
	{
		return;
	}
	const float TurnAngle = FMath::Abs(DeltaYaw);
	if (TurnAngle < StandingAimLimit)
	{
		return;
	}

	const auto& Choices = DeltaYaw < 0.0f ? StandingTurnLeft : StandingTurnRight;
	const int32 Index = TurnAngle < 67.5f ? 0 : (TurnAngle < 135.0f ? 1 : 2);
	if (!Choices.IsValidIndex(Index) || !Choices[Index])
	{
		return;
	}

	UAnimSequence* Sequence = Choices[Index];
	const float StartYaw = Sequence->EvaluateCurveData(TEXT("TurnYaw"), 0.0f);
	const float EndYaw = Sequence->EvaluateCurveData(TEXT("TurnYaw"), Sequence->GetPlayLength());
	if (FMath::IsNearlyEqual(StartYaw, EndYaw))
	{
		return;
	}

	StandingTurnSequence = Sequence;
	StandingTurnCurveDirection = FMath::Sign(DeltaYaw) * FMath::Sign(EndYaw - StartYaw);
	AppliedTurnCurveYaw = StartYaw;
	StandingTurnMontage = PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), 0.12f, 0.12f, 1.0f, 1, 0.0f);
}

void UWPlayerAnimInstance::StopStandingTurn()
{
	if (StandingTurnMontage && Montage_IsActive(StandingTurnMontage))
	{
		Montage_Stop(0.12f, StandingTurnMontage);
	}
	StandingTurnMontage = nullptr;
	StandingTurnSequence = nullptr;
	StandingTurnCurveDirection = 0.0f;
	AppliedTurnCurveYaw = 0.0f;
}
