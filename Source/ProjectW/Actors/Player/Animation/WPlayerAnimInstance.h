// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "WPlayerAnimInstance.generated.h"

class UCharacterMovementComponent;
class AWPlayerCharacter;
class UAnimSequence;
class UAnimMontage;

/** 수평 속도·방향으로 이동을 표시하고 정지 회전의 발 디딤을 관리한다. */
UCLASS()
class PROJECTW_API UWPlayerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void NativeUninitializeAnimation() override;

	/** 클립의 진행 각도에서 이미 몸에 적용한 각도를 빼서 반환한다. */
	float ConsumeStandingTurnStep(float DeltaSeconds);

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	TObjectPtr<AWPlayerCharacter> Owner;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	TObjectPtr<UCharacterMovementComponent> CharacterMovement;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	float MovementSpeed = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	float Direction = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	bool bIsFalling = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	bool bIsCrouching = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "AnimInstance")
	bool bIsJumping = false;

	/** AnimGraph에서 발이 향하는 방향과 커서 조준 사이의 상체 회전을 적용한다. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Animation|Turning")
	FRotator StandingAimRotation = FRotator::ZeroRotator;

	/** 이 각도까지는 상체로 조준하고, 차이가 커지면 발 디딤 클립으로 전환한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Turning", meta = (ClampMin = "1", ClampMax = "90"))
	float StandingAimLimit = 45.0f;

	/** 45·90·180도 순서의 제자리 클립이다. TurnYaw 커브가 몸 회전을 결정한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Turning")
	TArray<TObjectPtr<UAnimSequence>> StandingTurnLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Turning")
	TArray<TObjectPtr<UAnimSequence>> StandingTurnRight;

private:
	void UpdateStandingTurn(float DeltaSeconds);
	void StopStandingTurn();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> StandingTurnMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StandingTurnSequence;

	float StandingTurnCurveDirection = 0.0f;
	float AppliedTurnCurveYaw = 0.0f;
};
