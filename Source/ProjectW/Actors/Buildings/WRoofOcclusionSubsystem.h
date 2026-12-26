// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "WRoofOcclusionSubsystem.generated.h"

class APlayerCameraManager;
class APawn;
class UNiagaraComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UWCameraOcclusionMaterials;
class UWLocalPlayerViewSubsystem;

/** 현재 월드의 카메라 가림과 가시 표면 조준을 관리한다. */
UCLASS(Config = Game)
class PROJECTW_API UWRoofOcclusionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// CPD 0~4는 그을림·잔열·무늬·젖음·성에가 사용한다.
	static constexpr int32 SurfaceDataCount = 5;
	static constexpr int32 CircleDataIndex = 9;
	static constexpr int32 CircleStrengthIndex = 13;
	static constexpr int32 CircleViewHeightIndex = 14;
	static constexpr int32 CircleLayerCountIndex = 15;

	// CPD 16~20은 카메라 상대 깊이 평면과 경계의 전이 폭을 공유한다.
	static constexpr int32 CircleDepthPlaneIndex = 16;
	static const FName SurfaceEffectTag;

	/** 카메라 암이 충돌한 부재를 이 시스템의 가림이 대신 처리할 수 있는지 확인한다. */
	bool CanOccludeCamera(const UPrimitiveComponent* Component) const;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** 시선을 가린 컴포넌트만 보관하고 이탈 시 원래 표현을 복원한다. */
	struct FOccludedSurface
	{
		TWeakObjectPtr<UStaticMeshComponent> Film;
		TArray<TStrongObjectPtr<UMaterialInterface>> OriginalOverrides;
		TArray<TWeakObjectPtr<UMaterialInterface>> AppliedMaterials;
		float Openness = 0;
		float CloseDelay = 0;
		float CircleStrength = 0;
		float LayerCount = 1;
		FVector4 Circle = FVector4(0, 0, 0, 0);
	};

	/** 공용 카메라 확정 시점의 POV를 사용해 현재 가려진 부재를 갱신한다. */
	void UpdateView(APawn* Pawn, const APlayerCameraManager& Camera, float DeltaSeconds);

	/** 가시 표면만 선택한다. 조준 뒤의 술법 충돌과 차폐에는 관여하지 않는다. */
	bool TraceCursorSurface(const APawn& Pawn, const FVector& Start, const FVector& End, FHitResult& OutHit) const;

	void ResetView();
	FVector4 UpdateCircleProjection(const APawn& Pawn, const FVector& Target);
	TOptional<double> GetAimOcclusionLimit(const FOccludedSurface& Surface, const FVector& HitPoint) const;
	void StartSurface(UStaticMeshComponent& Mesh, FOccludedSurface& Surface) const;
	void RestoreSurface(UStaticMeshComponent* Mesh, FOccludedSurface& Surface) const;
	void UpdateSurfaces(const TMap<UStaticMeshComponent*, int32>& Requested, const FVector4& Circle, const FVector& PlayerLocation,
		float DeltaSeconds);

	UPROPERTY(Config)
	TSoftObjectPtr<UWCameraOcclusionMaterials> SurfaceMaterials;

	UPROPERTY(Config)
	TSoftObjectPtr<UMaterialInterface> DefaultMaskedMaterial;

	UPROPERTY(Config)
	TSoftObjectPtr<UMaterialInterface> DefaultTranslucentMaterial;

	UPROPERTY(Transient)
	TObjectPtr<const UWCameraOcclusionMaterials> LoadedSurfaceMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedDefaultMasked;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedDefaultTranslucent;

	TWeakObjectPtr<UWLocalPlayerViewSubsystem> LocalView;
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FOccludedSurface> OccludedSurfaces;
	TSet<TWeakObjectPtr<UNiagaraComponent>> DimmedEffects;
	TWeakObjectPtr<const APawn> PreviousPawn;
	FVector PreviousPawnLocation = FVector::ZeroVector;
	FVector PreviousCameraLocation = FVector::ZeroVector;
	FIntRect CircleViewRect;
	FMatrix CircleViewProjection = FMatrix::Identity;

	FVector CircleDepthDirection = FVector::ZeroVector;
	double CircleDepthEnd = 0;
};
