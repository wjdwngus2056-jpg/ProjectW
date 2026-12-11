// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WStatusPart.h"
#include "WStatusEffectComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_ThreeParams(FWStatusChanged, FName, FName, bool);

/** Actor의 유일한 상태 작성자. 몸 전체와 독립 부위를 같은 수명으로 관리한다. */
UCLASS(ClassGroup = (Status), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWStatusEffectComponent();

	UPROPERTY(EditAnywhere, Instanced, Category = "Status")
	TArray<TObjectPtr<UWStatusPart>> Parts;

	UPROPERTY(EditAnywhere, Category = "Status")
	FGameplayTagContainer ActorTags;

	UPROPERTY(EditAnywhere, Category = "Status")
	TObjectPtr<UDataTable> Definitions;

	/** 충돌체가 중복·미등록인 경우 임의의 부위로 적용하지 않는다. */
	UWStatusPart* Resolve(const UPrimitiveComponent* Surface) const;
	UWStatusPart* FindPart(FName Id) const;
	const FWStatusEffectDefinition* FindDefinition(FName Id) const;
	bool ApplyContact(const UPrimitiveComponent* Surface, const FGameplayTagContainer& Tags,
		float Amount, AActor* Source = nullptr);
	bool RefreshSlow(AActor* Source, FName EffectId, float Reduction, float Duration);
	float GetSpeedMultiplier() const;
	void RemoveSource(const AActor* Source);
	void SetSimulationEnabled(bool bEnabled);
	bool IsSimulationEnabled() const { return bSimulationEnabled; }
	FWStatusChanged OnStatusChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool bSimulationEnabled = true;
	void ClearTransient();
};
