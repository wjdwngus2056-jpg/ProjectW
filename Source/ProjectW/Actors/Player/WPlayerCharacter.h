// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WPlayerCharacter.generated.h"

struct FInputActionValue;
class UCameraComponent;
class USpringArmComponent;
class UWSkillComponent;
class UWHealthComponent;
class UWCombatTeamComponent;
class UWFireSuppressionComponent;

/** 플레이어 캐릭터 */
UCLASS()
class PROJECTW_API AWPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AWPlayerCharacter();
	
protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	
public:
	AActor* FindInteractionTarget() const;	
	void SetMovementReferenceYaw(float NewYaw);
	
private:
	/** 캐릭터의 이동 */
	void OnMoveAction(const FInputActionValue& value);
	
	/** 상호작용 */
	void OnInteractionAction(const FInputActionValue& value);

	void OnBasicAttackAction();
	void OnBasicAttackReleased();
	void OnSpecialAttackAction();
	void OnSpecialAttackReleased();

	/** 고정 진압 도구 입력만 전달한다. 판정·누적량은 도구와 화재가 소유한다. */
	void OnSuppressionStarted();
	void OnSuppressionAim();
	void OnSuppressionReleased();

	uint64 BasicAttackExecutionId = 0;
	uint64 SpecialAttackExecutionId = 0;

	UPROPERTY(VisibleAnywhere, Category = "Ability")
	TObjectPtr<UWSkillComponent> SkillComponent;

	// 체력·피아 관계는 AI도 조합하는 컴포넌트가 소유한다.
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UWHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UWCombatTeamComponent> CombatTeam;

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UWFireSuppressionComponent> SuppressionTool;
	
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> SpringArmComp;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> MainCamera;
	
public:
	/** 캐릭터 이동 시 기준이 될 Yaw 각도 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	float MovementReferenceYaw = 0.0f;
};
