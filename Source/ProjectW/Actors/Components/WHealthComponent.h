// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WHealthComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FWHealthDamaged, float, AActor*);
DECLARE_MULTICAST_DELEGATE(FWHealthDied);
DECLARE_MULTICAST_DELEGATE_TwoParams(FWHealthChanged, float, float);

/** 플레이어·AI 공용 체력. 피해 검증·피격·최초 사망 전이를 소유하며 미션 결과는 결정하지 않는다. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTW_API UWHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWHealthComponent();

	UPROPERTY(EditAnywhere, Category="Health", meta=(ClampMin="1"))
	float MaxHealth = 100.0f;

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDead() const { return bDead; }

	/** 최대 체력 변경도 같은 값 알림을 거친다. 현재 체력은 새 최대값으로 제한한다. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void SetMaxHealth(float NewMaxHealth);

	/** 실제 회복 요청도 생존·미션 실행·최대값을 검사한다. 부활이나 음수 피해로 처리하지 않는다. */
	bool CanReceiveHealing() const { return bDamageEnabled && !bDead && Health < MaxHealth; }
	bool CanReceiveSupport() const { return bDamageEnabled && !bDead; }
	bool TryRestoreHealth(float Amount);
	/** 동료 보호는 수신자 수명의 시간 제한 상태다. 재사용은 최댓값과 만료 시각만 갱신한다. */
	bool TryApplyProtection(float Reduction, float Seconds);

	/** 미션 종료 시나 활성화 전에는 피해 접수를 막는다. 이 설정은 사망 상태를 바꾸지 않는다. */
	void SetDamageEnabled(bool bEnabled) { bDamageEnabled = bEnabled; if (!bEnabled) ProtectionUntil = 0; }

	FWHealthDamaged OnDamaged;
	FWHealthDied OnDied;
	// 수신자는 상태 소유자를 다시 조회하지 않고 현재/최대 체력 값만 받는다.
	FWHealthChanged OnHealthChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* Type,
		AController* Instigator, AActor* Causer);

	float Health = 0;
	bool bDead = false;
	bool bDamageEnabled = true;
	float ProtectionReduction = 0;
	double ProtectionUntil = 0;
};
