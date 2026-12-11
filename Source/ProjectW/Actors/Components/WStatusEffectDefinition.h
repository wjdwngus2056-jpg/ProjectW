// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "WStatusEffectDefinition.generated.h"

class UNiagaraSystem;
class USoundBase;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EWStatusEffect : uint8
{
	Burning,
	Surface,
	Movement
};

UENUM(BlueprintType)
enum class EWStatusReapply : uint8
{
	Refresh,
	Extend,
	Ignore
};

/** 같은 부위의 활성 상태가 입력 축적에 주는 보정이다. */
USTRUCT(BlueprintType)
struct FWStatusInteraction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FName ActiveStatus;

	UPROPERTY(EditAnywhere)
	float AccumulationMultiplier = 1;
};

/** 자체 Ability가 전달한 접촉을 상태로 해석한다. 행 포인터는 실행에 보관하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWStatusEffectDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	FGameplayTagContainer InputTags;

	UPROPERTY(EditAnywhere)
	FGameplayTagContainer RequiredTargetTags;

	UPROPERTY(EditAnywhere)
	FGameplayTagContainer BlockedTargetTags;

	UPROPERTY(EditAnywhere)
	float Threshold = 100;

	UPROPERTY(EditAnywhere)
	float InputScale = 1;

	UPROPERTY(EditAnywhere)
	float DecayPerSecond = 20;

	UPROPERTY(EditAnywhere)
	float Duration = 5;

	UPROPERTY(EditAnywhere)
	EWStatusReapply Reapply = EWStatusReapply::Refresh;

	UPROPERTY(EditAnywhere)
	float MaximumDuration = 30;

	UPROPERTY(EditAnywhere)
	EWStatusEffect Effect = EWStatusEffect::Surface;

	UPROPERTY(EditAnywhere)
	float MovementMultiplier = 1;

	UPROPERTY(EditAnywhere)
	float PeriodicDamage = 0;

	UPROPERTY(EditAnywhere)
	float Period = 1;

	UPROPERTY(EditAnywhere)
	TArray<FWStatusInteraction> Interactions;

	/** 기존 그을림 0/1/2와 겹치지 않는 젖음·성에 진행값이다. */
	UPROPERTY(EditAnywhere)
	int32 PrimitiveDataIndex = -1;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UNiagaraSystem> StartEffect;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UNiagaraSystem> LoopEffect;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UNiagaraSystem> EndEffect;

	UPROPERTY(EditAnywhere)
	TObjectPtr<USoundBase> StartSound;

	UPROPERTY(EditAnywhere)
	TObjectPtr<USoundBase> LoopSound;

	UPROPERTY(EditAnywhere)
	TObjectPtr<USoundBase> EndSound;

	/** 상태 전용 오버레이만 사용하며 기본 그을림 머티리얼을 덮어쓰지 않는다. */
	UPROPERTY(EditAnywhere)
	TObjectPtr<UMaterialInterface> OverlayMaterial;

	/** 잘못된 편집값은 축적/기간/효과를 일부만 적용하지 않고 거부한다. */
	bool IsValid() const
	{
		return FMath::IsFinite(Threshold) && Threshold > 0 && FMath::IsFinite(InputScale) && InputScale >= 0 &&
			FMath::IsFinite(DecayPerSecond) && DecayPerSecond >= 0 && FMath::IsFinite(Duration) &&
			(Effect == EWStatusEffect::Burning ? Duration < 0 : Duration > 0) &&
			FMath::IsFinite(MaximumDuration) && MaximumDuration > 0 &&
			FMath::IsFinite(MovementMultiplier) && MovementMultiplier >= 0 && MovementMultiplier <= 1 &&
			FMath::IsFinite(PeriodicDamage) && PeriodicDamage >= 0 && FMath::IsFinite(Period) && Period >= 0.1f &&
			(PrimitiveDataIndex == -1 || (PrimitiveDataIndex >= 3 && PrimitiveDataIndex < 36));
	}

};
