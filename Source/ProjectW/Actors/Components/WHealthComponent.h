// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WHealthComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FWHealthDamaged, float, AActor*);
DECLARE_MULTICAST_DELEGATE(FWHealthDied);

/** 플레이어·AI 공용 체력. 피해 검증·피격·최초 사망 전이를 소유하며 미션 결과는 결정하지 않는다. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTW_API UWHealthComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UWHealthComponent();
	UPROPERTY(EditAnywhere, Category="Health", meta=(ClampMin="1")) float MaxHealth = 100.0f;
	UFUNCTION(BlueprintPure, Category="Health") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category="Health") bool IsDead() const { return bDead; }
	/** ミッション終了・未開放の敵は担当オブジェクトが被害受付を閉じる。蘇生はしない。 */
	void SetDamageEnabled(bool bEnabled) { bDamageEnabled = bEnabled; }
	FWHealthDamaged OnDamaged;
	FWHealthDied OnDied;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION() void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* Type,
		AController* Instigator, AActor* Causer);
	float Health = 0;
	bool bDead = false;
	bool bDamageEnabled = true;
};
