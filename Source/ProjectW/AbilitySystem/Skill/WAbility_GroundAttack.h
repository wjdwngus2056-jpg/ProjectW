// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "Engine/DataTable.h"
#include "WAbility_GroundAttack.generated.h"

class AWTemporaryFireTile;

/** 준비 때 지면 범위를 고정한다. 자식은 커밋 후의 고유 동작만 구현한다. */
UCLASS(Abstract)
class PROJECTW_API UWAbility_GroundAttack : public UWAbility
{
	GENERATED_BODY()

public:
	virtual float GetAIUseRange() const override { return UseRange; }

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void ExecuteAttack(uint64 ExecutionId) PURE_VIRTUAL(UWAbility_GroundAttack::ExecuteAttack, );
	virtual float GetActiveDuration() const { return 0; }
	virtual void ConfigureTelegraph(FWAttackTelegraph& Snapshot) const {}
	void DamageFootprint(float Amount, const TArray<TObjectPtr<AWTemporaryFireTile>>* Tiles = nullptr);

	UPROPERTY(EditDefaultsOnly, Category = "Ground Attack", meta = (ClampMin = "0.01"))
	float WindupSeconds = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Ground Attack", meta = (ClampMin = "1"))
	float UseRange = 650;

	UPROPERTY(EditDefaultsOnly, Category = "Ground Attack", meta = (ClampMin = "0"))
	float Damage = 20;

	/** 지면에 투영하기 전의 시전자 전방 오프셋. 준비 중 위치·방향을 다시 추적하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Ground Attack")
	float CenterForwardOffset = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Ground Attack|Presentation", meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle ImpactCue;

	FWAttackFootprint Footprint;
	int32 TelegraphId = 0;

private:
	void Trigger(uint64 ExecutionId);
};

/** 보스 주변 원형 범위의 1회 폭발. 예고와 피해가 같은 원기둥 스냅샷을 사용한다. */
UCLASS()
class PROJECTW_API UWAbility_RadialExplosion : public UWAbility_GroundAttack
{
	GENERATED_BODY()

public:
	UWAbility_RadialExplosion();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void ExecuteAttack(uint64 ExecutionId) override;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "1"))
	float Radius = 600;
};

/** 3×3 독립 임시 타일과 고정 주기 위험 판정을 소유한다. 종료·취소에서 모두 제거한다. */
UCLASS()
class PROJECTW_API UWAbility_FireStomp : public UWAbility_GroundAttack
{
	GENERATED_BODY()

public:
	UWAbility_FireStomp();

protected:
	virtual bool CanActivateCustom(const FWAbilityContext& Context) const override;
	virtual void OnActivate(const FWAbilityContext& Context) override;
	virtual void ExecuteAttack(uint64 ExecutionId) override;
	virtual void OnEnd(bool bCancelled) override;
	virtual float GetActiveDuration() const override { return LifetimeSeconds; }
	virtual void ConfigureTelegraph(FWAttackTelegraph& Snapshot) const override;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Stomp", meta = (ClampMin = "1"))
	float CellSize = 200;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Stomp", meta = (ClampMin = "0.1"))
	float LifetimeSeconds = 2.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Stomp", meta = (ClampMin = "0.05"))
	float DamageInterval = 0.5f;

	/** 외형·화염 에셋만 교체한다. 일반 맵 화재 BP를 지정할 수 없도록 전용 계열로 제한한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Stomp")
	TSubclassOf<AWTemporaryFireTile> TileClass;

private:
	void DamageTick(uint64 ExecutionId);
	void Expire(uint64 ExecutionId);
	void RefreshHazardSubAreas();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AWTemporaryFireTile>> Tiles;

	double ExpiresAt = 0;
};
