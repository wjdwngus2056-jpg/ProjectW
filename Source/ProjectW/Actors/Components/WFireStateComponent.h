// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WFireStateComponent.generated.h"

/** 임의의 오브젝트·타일에 조합하는 가연성 상태. 화염 강도와 소모되는 연소 내구도를 따로 소유한다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFireStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireStateComponent();

	/** 명중 경로가 전달한 속성·진압량만 검사한다. 입력 키나 스킬 클래스 이름에 의존하지 않는다. */
	float TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount);

	bool CanIgnite() const;
	bool TryIgnite();
	void SetSimulationEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsExtinguished() const { return Intensity <= 0; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetBurnResistance() const { return BurnResistance; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsBurnedOut() const { return BurnResistance <= 0; }

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float MaximumIntensity = 100;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float MaximumBurnResistance = 120;

	/** 화염이 남아 있는 시간에만 내구도를 소모한다. 꺼지거나 재발화해도 남은 값은 복구하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.1"))
	float BurnResistanceLossPerSecond = 1;

	UPROPERTY(EditAnywhere, Category = "Fire")
	bool bStartsBurning = false;

	UPROPERTY(EditAnywhere, Category = "Fire")
	FGameplayTag RequiredSuppressionTag;

	UPROPERTY(EditAnywhere, Category = "Fire")
	FWFireSpreadSettings SpreadSettings;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Fire")
	float Intensity = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Fire")
	float BurnResistance = 0;

	float SpreadElapsed = 0;
	bool bSimulationEnabled = true;
};
