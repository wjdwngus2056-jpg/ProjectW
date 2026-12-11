// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WStatusEffectDefinition.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WStatusPart.generated.h"

class UWStatusEffectComponent;
class UNiagaraComponent;
class UAudioComponent;
DECLARE_LOG_CATEGORY_EXTERN(LogWStatus, Log, All);
DECLARE_MULTICAST_DELEGATE(FWStatusFireAppearanceChanged);

class UPrimitiveComponent;
class UMeshComponent;

/** 임의의 오브젝트·타일에 조합하는 가연성 상태. 화염 강도와 소모되는 연소 내구도를 따로 소유한다. */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class PROJECTW_API UWStatusPart : public UObject
{
	GENERATED_BODY()

public:
	UWStatusPart();
	AActor* GetOwner() const;
	virtual UWorld* GetWorld() const override;
	bool HasBegunPlay() const;
	void Initialize();
	void Advance(float DeltaTime);
	bool HasPendingWork() const { return !States.IsEmpty() || Intensity > 0 || ReignitionRemaining > 0; }
	void ClearTransient();
	void RemoveSource(const AActor* Source);
	bool Accumulate(const FGameplayTagContainer& Tags, float Amount, AActor* Source = nullptr);
	bool RefreshStatus(FName Id, AActor* Source, float Magnitude = -1, float DurationOverride = -1, FName StackKey = NAME_None);
	bool IsActive(FName Id) const;
	float GetProgress(FName Id) const;
	float GetSpeedMultiplier() const;
	TArray<UMeshComponent*> GetPresentationMeshes() const;

	/** 안정 부위 ID와 충돌/표현 연결은 편집 데이터이며 상태는 이 객체만 쓴다. */
	UPROPERTY(EditAnywhere, Category = "Status")
	FName PartId = TEXT("Body");

	UPROPERTY(EditAnywhere, Category = "Status")
	bool bWholeBody = false;

	UPROPERTY(EditAnywhere, Category = "Status")
	bool bCombustible = true;

	UPROPERTY(EditAnywhere, Category = "Status")
	FGameplayTagContainer TargetTags;

	UPROPERTY(EditAnywhere, Category = "Status")
	TMap<FGameplayTag, float> Resistances;

	UPROPERTY(EditAnywhere, Category = "Status")
	TArray<FComponentReference> CollisionComponents;

	UPROPERTY(EditAnywhere, Category = "Status")
	TArray<FComponentReference> PresentationMeshes;

	/** 같은 Actor 안의 가연성 메시 부위다. 비워두면 기존 단일 표면 Actor와 호환한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Surface", meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.PrimitiveComponent"))
	FComponentReference SurfaceComponent;

	bool HasExplicitSurface() const;
	UPrimitiveComponent* GetSurfacePrimitive() const;
	FBox GetSurfaceBounds() const;

	/** 실제 명중 부위에 연결된 상태만 선택한다. 명시적 표면이 없는 단일 Actor도 지원한다. */
	static UWStatusPart* FindForSurface(const UPrimitiveComponent* Surface);

	/** 명중 경로가 전달한 속성·진압량만 검사한다. 입력 키나 스킬 클래스 이름에 의존하지 않는다. */
	float TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount, float ExtraReignitionDelay = 0);

	/** 화염 속성이 실제 명중한 경우에만 확률 발화를 요청한다. 재점화 대기는 모든 경로가 공유한다. */
	bool TryApplySkillIgnition(const FGameplayTagContainer& SkillTags, const FWFireIgnitionChance& Chance);

	bool CanIgnite() const;
	bool TryIgnite();
	bool TryIgniteWithProbability(float Probability);
	void SetSimulationEnabled(bool bEnabled);

	/** 연출은 초기 값을 읽은 뒤 화염 강도나 연소 상태가 달라질 때만 갱신한다. */
	FWStatusFireAppearanceChanged OnAppearanceChanged;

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

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Fire")
	float Intensity = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Fire")
	float BurnResistance = 0;

	friend class UWStatusEffectComponent;
	struct FState
	{
		FName Id;
		FName StackKey;
		TWeakObjectPtr<AActor> Source;
		float Accumulation = 0;
		float Remaining = 0;
		float PeriodElapsed = 0;
		float Multiplier = 1;
		bool bActive = false;
	};
	TArray<FState> States;
	void Present(FName Id, bool bStarting, bool bEnding);
	void StopFire(bool bProtection, float Extra = 0);
	bool StartFire();

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UNiagaraComponent>> Loops;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAudioComponent>> Sounds;

	float SpreadElapsed = 0;
	float ReignitionRemaining = 0;
	bool bSimulationEnabled = true;
};
