// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WPlayerCharacter.generated.h"

struct FInputActionValue;
class UCameraComponent;
class UCapsuleComponent;
class USpringArmComponent;
class UWSkillComponent;
class UWHealthComponent;
class UWCombatTeamComponent;
class UWLearnedSkillsComponent;
class UWInventoryComponent;
class UWHotbarInputComponent;
class UCurveFloat;
class UWRuneRewardSession;
class UWMissionVariantComponent;

class UWStatusEffectComponent;

/** 플레이어 캐릭터 */
UCLASS()
class PROJECTW_API AWPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

protected:
	/** 몸 전체와 부위별 상태 및 편집 오버라이드의 유일한 소유 참조다. */
	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;


public:
	AWPlayerCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** 이동 기준축은 유지하고 몸의 조준 회전만 발 디딤에 맞춘다. */
	virtual void FaceRotation(FRotator NewControlRotation, float DeltaTime = 0.0f) override;
	
protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	virtual void PossessedBy(AController* NewController) override;
	
public:
	AActor* FindInteractionTarget() const;	
	void SetMovementReferenceYaw(float NewYaw);
	
private:
	/** 미션 한정 변주 선택만 보관한다. 장착 저장과 입력 배정은 기존 소유자를 사용한다. */
	UPROPERTY(VisibleAnywhere, Category = "Ability")
	TObjectPtr<UWMissionVariantComponent> MissionVariants;

	/** 보상 선택 요청 연결만 소유하며 강화석 후보는 월드 오브젝트에 남긴다. */
	UPROPERTY(VisibleAnywhere, Category="Items")
	TObjectPtr<UWRuneRewardSession> RuneRewardSession;

	/** 미션 강화석과 장비 개체는 Items 컴포넌트가 소유한다. */
	UPROPERTY(VisibleAnywhere, Category = "Items")
	TObjectPtr<UWInventoryComponent> Inventory;

	/** 캐릭터의 이동 */
	void OnMoveAction(const FInputActionValue& value);
	
	/** 상호작용 */
	void OnInteractionAction(const FInputActionValue& value);

	/** 달리기 입력의 완료·취소와 빙의 해제 때 걷기로 복구한다. */
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintStopped(const FInputActionValue& Value);
	void UpdateMovementSpeed();

	bool bSprintRequested = false;
	float MovementDirectionAngle = 0.0f;

	// 단축바 입력은 서클 배치와 독립적으로 해석한다.
	UPROPERTY(VisibleAnywhere, Category = "Ability")
	TObjectPtr<UWHotbarInputComponent> HotbarInput;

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

	/** 적 볼트가 맞힐 수 있는 피격 영역이다. 캐릭터 이동 스윕에는 루트 캡슐만 사용한다. */
	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UCapsuleComponent> ProjectileHitCapsule;

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> SpringArmComp;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> MainCamera;
	
public:
	/** 캐릭터 이동 시 기준이 될 Yaw 각도 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	float MovementReferenceYaw = 0.0f;

	/** 리타기팅한 전진 클립의 월드 보폭을 기준으로 지정한다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1"))
	float WalkSpeed = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1"))
	float RunSpeed = 360.0f;

	/** 샘플의 방향별 보폭 차이를 이동 속도로 반영한다. 정의는 곡선 에셋이 소유한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	TObjectPtr<UCurveFloat> WalkDirectionSpeed;

	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	TObjectPtr<UCurveFloat> RunDirectionSpeed;

	/** 이동 중에는 빠르게 조준하고, 정지 중에는 회전 클립의 각도 커브를 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "1"))
	float MovingTurnRate = 540.0f;
};
