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
class UWLearnedSkillsComponent;
class UWInventoryComponent;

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
	virtual void PossessedBy(AController* NewController) override;
	
public:
	AActor* FindInteractionTarget() const;	
	void SetMovementReferenceYaw(float NewYaw);
	
private:
	/** 미션 강화석과 장비 개체는 Items 컴포넌트가 소유한다. */
	UPROPERTY(VisibleAnywhere, Category = "Items")
	TObjectPtr<UWInventoryComponent> Inventory;

	/** 캐릭터의 이동 */
	void OnMoveAction(const FInputActionValue& value);
	
	/** 상호작용 */
	void OnInteractionAction(const FInputActionValue& value);

	void OnBasicAttackAction();
	void OnBasicAttackReleased();
	void OnSpecialAttackAction();
	void OnSpecialAttackReleased();

	uint64 BasicAttackExecutionId = 0;
	uint64 SpecialAttackExecutionId = 0;

	UPROPERTY(VisibleAnywhere, Category = "Ability")
	TObjectPtr<UWSkillComponent> SkillComponent;

	// 캐릭터에는 영구 진행의 적용·구독 수명만 둔다. 저장 원본은 로컬 플레이어가 소유한다.
	UPROPERTY(VisibleAnywhere, Category = "Ability")
	TObjectPtr<UWLearnedSkillsComponent> LearnedSkills;

	// 체력·피아 관계는 AI도 조합하는 컴포넌트가 소유한다.
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UWHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UWCombatTeamComponent> CombatTeam;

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
