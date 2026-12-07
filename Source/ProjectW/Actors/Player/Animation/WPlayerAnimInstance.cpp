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
	UpdateStandingTurn();
}

void UWPlayerAnimInstance::NativeUninitializeAnimation()
{
	StopStandingTurn();
	Owner = nullptr;
	CharacterMovement = nullptr;
	Super::NativeUninitializeAnimation();
}

float UWPlayerAnimInstance::GetStandingTurnStep(float DeltaSeconds) const
{
	if (!StandingTurnSequence || !StandingTurnMontage || !Montage_IsPlaying(StandingTurnMontage))
	{
		return 0.0f;
	}

	// 제자리로 구운 원본 루트 회전 커브를 몸 회전의 보폭으로 사용한다.
	const float Time = Montage_GetPosition(StandingTurnMontage);
	const float NextTime = FMath::Min(Time + FMath::Max(0.0f, DeltaSeconds) * Montage_GetPlayRate(StandingTurnMontage),
		StandingTurnSequence->GetPlayLength());
	const float PreviousYaw = StandingTurnSequence->EvaluateCurveData(TEXT("TurnYaw"), Time);
	const float NextYaw = StandingTurnSequence->EvaluateCurveData(TEXT("TurnYaw"), NextTime);
	return FMath::Abs(NextYaw - PreviousYaw);
}

void UWPlayerAnimInstance::UpdateStandingTurn()
{
	const AController* Controller = Owner->GetController();
	if (!Controller || Controller->IsLookInputIgnored() || MovementSpeed > 5.0f || bIsFalling || bIsCrouching)
	{
		StopStandingTurn();
		return;
	}

	const float DeltaYaw = FMath::FindDeltaAngleDegrees(Owner->GetActorRotation().Yaw, Controller->GetControlRotation().Yaw);
	if (FMath::Abs(DeltaYaw) < 2.0f)
	{
		StopStandingTurn();
		return;
	}

	const float Sign = FMath::Sign(DeltaYaw);
	if (StandingTurnMontage && Montage_IsPlaying(StandingTurnMontage))
	{
		if (Sign == StandingTurnSign)
		{
			return;
		}
		StopStandingTurn();
	}
	// 작은 커서 흔들림에는 발 디딤을 다시 시작하지 않는다.
	if (FMath::Abs(DeltaYaw) < 12.0f)
	{
		return;
	}

	const auto& Choices = Sign < 0.0f ? StandingTurnLeft : StandingTurnRight;
	const int32 Index = FMath::Abs(DeltaYaw) < 67.5f ? 0 : (FMath::Abs(DeltaYaw) < 135.0f ? 1 : 2);
	if (!Choices.IsValidIndex(Index) || !Choices[Index])
	{
		return;
	}

	StandingTurnSequence = Choices[Index];
	StandingTurnSign = Sign;
	StandingTurnMontage = PlaySlotAnimationAsDynamicMontage(StandingTurnSequence, TEXT("DefaultSlot"), 0.12f, 0.12f);
}

void UWPlayerAnimInstance::StopStandingTurn()
{
	if (StandingTurnMontage && Montage_IsActive(StandingTurnMontage))
	{
		Montage_Stop(0.12f, StandingTurnMontage);
	}
	StandingTurnMontage = nullptr;
	StandingTurnSequence = nullptr;
	StandingTurnSign = 0.0f;
}
