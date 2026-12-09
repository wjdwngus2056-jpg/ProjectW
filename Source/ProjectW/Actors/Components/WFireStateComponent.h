// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WFireStateComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogWFire, Log, All);
DECLARE_MULTICAST_DELEGATE(FWFireAppearanceChanged);

class UPrimitiveComponent;

/** 임의의 오브젝트·타일에 조합하는 가연성 상태. 화염 강도와 소모되는 연소 내구도를 따로 소유한다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFireStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireStateComponent();

	/** 같은 Actor 안의 가연성 메시 부위다. 비워두면 기존 단일 표면 Actor와 호환한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Surface", meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.PrimitiveComponent"))
	FComponentReference SurfaceComponent;

	bool HasExplicitSurface() const;
	UPrimitiveComponent* GetSurfacePrimitive() const;
	FBox GetSurfaceBounds() const;

	/** 실제 명중 부위에 연결된 상태만 선택한다. 명시적 표면이 없는 단일 Actor도 지원한다. */
	static UWFireStateComponent* FindForSurface(const UPrimitiveComponent* Surface);

	/** 명중 경로가 전달한 속성·진압량만 검사한다. 입력 키나 스킬 클래스 이름에 의존하지 않는다. */
	float TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount, float ExtraReignitionDelay = 0);

	/** 화염 속성이 실제 명중한 경우에만 확률 발화를 요청한다. 재점화 대기는 모든 경로가 공유한다. */
	bool TryApplySkillIgnition(const FGameplayTagContainer& SkillTags, const FWFireIgnitionChance& Chance);

	bool CanIgnite() const;
	bool TryIgnite();
	bool TryIgniteWithProbability(float Probability);
	void SetSimulationEnabled(bool bEnabled);

	/** 연출은 초기 값을 읽은 뒤 화염 강도나 연소 상태가 달라질 때만 갱신한다. */
	FWFireAppearanceChanged OnAppearanceChanged;

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsExtinguished() const { return Intensity <= 0; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetBurnResistance() const { return BurnResistance; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsBurnedOut() const { return BurnResistance <= 0; }

	/** 표현용 누적 연소율. 진압·재발화로 복구되지 않는 내구도를 기준으로 한다. */
	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetBurnFraction() const { return FMath::Clamp(1 - BurnResistance / MaximumBurnResistance, 0.0f, 1.0f); }

	bool IsSimulationEnabled() const { return bSimulationEnabled; }

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetReignitionCooldownRemaining() const;

	/** 완전히 진압된 최초 전이부터 발화를 거부하는 시간. 이미 꺼진 표면에 물을 맞혀 연장하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.0"))
	float ReignitionDelay = 5;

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
	double ReignitionAllowedTime = 0;
	bool bSimulationEnabled = true;
};
