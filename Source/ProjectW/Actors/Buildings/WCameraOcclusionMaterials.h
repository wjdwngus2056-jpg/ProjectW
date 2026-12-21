// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WCameraOcclusionMaterials.generated.h"

class UMaterialInterface;

/** 같은 표면 계열을 원 밖과 원 안에서 그릴 때 사용할 한 쌍의 재질이다. */
USTRUCT(BlueprintType)
struct FWCameraOcclusionMaterial
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Camera Occlusion")
	TObjectPtr<UMaterialInterface> Masked;

	UPROPERTY(EditAnywhere, Category = "Camera Occlusion")
	TObjectPtr<UMaterialInterface> Translucent;

};

/** 공용 원 안에서 겹치는 기와와 천장의 투명도를 보정할 재질 쌍이다. */
UCLASS(BlueprintType)
class PROJECTW_API UWCameraOcclusionMaterials : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Camera Occlusion")
	TMap<TObjectPtr<UMaterialInterface>, FWCameraOcclusionMaterial> Materials;
};
