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
class UTextRenderComponent;

/** AI 실체의 공통 수명과 컴포넌트 조합. 역할 판단은 프로필/트리에 맡긴다. */
UCLASS()
class PROJECTW_API AWAICharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AWAICharacter();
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
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWCombatTeamComponent> Team;

	UPROPERTY(VisibleAnywhere, Category="Combat")
	TObjectPtr<UWSkillComponent> Skills;

private:
	void HandleDeath();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PrototypeBody;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> PrototypeStatus;
	bool bAgentEnabled = false;
	double HitFlashUntil = 0;
};
