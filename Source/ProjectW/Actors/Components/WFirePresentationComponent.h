// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "WFirePresentationComponent.generated.h"

class UMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UWStatusPart;

/** 가연성 Actor에 조합하는 표현 전용 컴포넌트. 연소 판정은 FireState가 소유한다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFirePresentationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFirePresentationComponent();

	/** 같은 Actor의 부위별 상태를 선택한다. 비우면 기존 단일 상태 표현과 호환한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Surface", meta = (UseComponentPicker, AllowedClasses = "/Script/ProjectW.WFireStateComponent"))
	FComponentReference StateComponent;

	/** 공용 상태 소유자 안의 안정 부위 ID다. 이전 컴포넌트 참조는 이관 읽기에만 쓴다. */
	UPROPERTY(EditAnywhere, Category = "Status")
	FName PartId = TEXT("Body");

	/** 공용 Niagara의 크기·발생량은 대상 메시의 월드 경계와 현재 강도에서 계산한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Presentation")
	TObjectPtr<UNiagaraSystem> FlameSystem;

	/** 메시별 CPD 슬롯을 이 컴포넌트가 소유한다. 머티리얼의 BurnAmount 슬롯과 일치시킨다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0", ClampMax = "35"))
	int32 BurnAmountDataIndex = 0;

	/** 잔열·무늬 시드는 표현 상태다. 화재 판정이나 내구도에 영향을 주지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0", ClampMax = "35"))
	int32 SurfaceHeatDataIndex = 1;

	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0", ClampMax = "35"))
	int32 PatternSeedDataIndex = 2;

	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float EmberCoolingDuration = 2.5f;

	/** 상태 전환은 즉시 반영하고, 연소 중 진행률·이동 경계만 이 주기로 조회한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float UpdateInterval = 0.1f;

	UPROPERTY(EditAnywhere, Category = "Fire|Presentation", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float FlameSizeMultiplier = 1;

	UPROPERTY(EditAnywhere, Category = "Fire|Presentation")
	float SurfaceHeightOffset = 0;

	/** Fire.Surface 태그가 있으면 해당 메시만 사용하고, 없으면 Ignore 태그 이외의 메시를 수집한다. */
	static const FName SurfaceMeshTag;
	static const FName IgnoredMeshTag;
	static const FName FlameComponentTag;

	bool HasFlameSystem() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdatePresentation();
	void UpdateFlamePlacement();

	UPROPERTY(Transient)
	TObjectPtr<UWStatusPart> FireState;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> FlameEffect;

	TArray<TWeakObjectPtr<UMeshComponent>> SurfaceMeshes;
	FBox LastFlameBounds = FBox(ForceInit);
	float LastFlameStrength = -1;
	float LastBurnAmount = -1;
	float SurfaceHeat = 0;
	float LastSurfaceHeat = -1;
	bool bLoopRequested = false;
	bool bOwnsFlameEffect = false;
};
