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

	/** 다음 프레임에 캐릭터가 회전할 수 있는 클립의 각도 변화량이다. */
	float GetStandingTurnStep(float DeltaSeconds) const;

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

	/** 45·90·180도 순서의 제자리 클립이다. TurnYaw 커브가 몸 회전을 결정한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation|Turning")
	TArray<TObjectPtr<UAnimSequence>> StandingTurnLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Animation|Turning")
	TArray<TObjectPtr<UAnimSequence>> StandingTurnRight;

private:
	void UpdateStandingTurn();
	void StopStandingTurn();

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> StandingTurnMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StandingTurnSequence;

	float StandingTurnSign = 0.0f;
};
