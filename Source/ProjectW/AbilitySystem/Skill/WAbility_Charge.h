// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WAbility_Charge.generated.h"

class UWStatusCharacterMovement;
class UWStatusEffectComponent;

/** 준비 때 잡은 지면 방향으로만 이동한다. 스킬 인스턴스가 예고·접촉 집합·회복과 이동 권한을 소유한다. */
UCLASS()
class PROJECTW_API UWAbility_Charge : public UWAbility
{
	GENERATED_BODY()

public:
	UWAbility_Charge();
	virtual float GetAIUseRange() const override { return UseRange; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void OnEnd(bool bCancelled) override;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "0.01"))
	float WindupSeconds = 1.05f;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "1"))
	float Distance = 700;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "1"))
	float Speed = 1050;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "1"))
	float UseRange = 750;

	/** 대상 중심 기준 반너비다. 이동 캡슐과 별개이며 예고 상자와 접촉 상자가 같은 값을 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "1"))
	float HitHalfWidth = 110;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "1"))
	float HitHalfHeight = 180;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "0"))
	float Damage = 18;

	UPROPERTY(EditDefaultsOnly, Category = "Charge", meta = (ClampMin = "0"))
	float RecoverySeconds = 1.25f;

private:
	enum class EPhase : uint8 { Idle, Windup, Moving, Recovery };
	void Advance(uint64 ExecutionId);
	void BeginRecovery(uint64 ExecutionId);
	void DamageSegment(uint64 ExecutionId, const FVector& From, const FVector& To);
	void HandleStatusChanged(FName PartId, FName StatusId, bool bActive);
	bool HasMovementControl() const;
	bool HasGround(const FVector& Position) const;
	float FindTravelDistance() const;

	TWeakObjectPtr<UWStatusCharacterMovement> Movement;
	TWeakObjectPtr<UWStatusEffectComponent> Status;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	FWAttackFootprint Footprint;
	float TravelDistance = 0;
	float Travelled = 0;
	double LastAdvanceAt = 0;
	double PhaseEndsAt = 0;
	int32 TelegraphId = 0;
	EPhase Phase = EPhase::Idle;
};
