// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WAICharacter.generated.h"

class UWAIAgentProfile;
class UWHealthComponent;
class UWSkillComponent;
class UWCombatTeamComponent;
class UStaticMeshComponent;
class UCapsuleComponent;
class UWEliteRuneRewardComponent;

class UWStatusEffectComponent;

/** AI 실체의 공통 수명과 컴포넌트 조합. 역할 판단은 프로필/트리에 맡긴다. */
UCLASS()
class PROJECTW_API AWAICharacter : public ACharacter
{
	GENERATED_BODY()

protected:
	/** 몸 전체와 부위별 상태 및 편집 오버라이드의 유일한 소유 참조다. */
	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;


public:
	AWAICharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	const UWAIAgentProfile* GetProfile() const { return Profile; }
	bool IsAgentEnabled() const;

	/** 미션 또는 사망 소유자가 개방/정리를 요청한다. 사망한 실체를 재활성화하지 않는다. */
	void SetAgentEnabled(bool bEnabled);

	UPROPERTY(EditAnywhere, Category="AI")
	TObjectPtr<UWAIAgentProfile> Profile;

	UPROPERTY(EditAnywhere, Category="AI")
	bool bStartsDormant = false;

	/** 테스트용 NPC 한정: 플레이어 따라가기만 검증한다. 정식 합류/자율 구조 규칙이 아니다. */
	UPROPERTY(EditAnywhere, Category="AI|Prototype")
	bool bTestFollowPlayer = false;

protected:
	/** 사망 보상은 조합 컴포넌트가 맡고 기본 일반 적에는 비활성 상태다. */
	UPROPERTY(VisibleAnywhere, Category="Items")
	TObjectPtr<UWEliteRuneRewardComponent> EliteReward;

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWCombatTeamComponent> Team;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWSkillComponent> Skills;

	/** 이동 캡슐과 분리해 스킬 투사체 질의에만 응답한다. 크기는 배치된 몸체 캡슐에 맞춘다. */
	UPROPERTY(VisibleAnywhere, Category = "Combat|Collision")
	TObjectPtr<UCapsuleComponent> ProjectileHitCapsule;

private:
	void HandleDeath();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PrototypeBody;

	bool bAgentEnabled = false;
};
