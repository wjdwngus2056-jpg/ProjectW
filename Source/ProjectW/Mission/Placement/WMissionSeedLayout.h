// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "WMissionSeedLayout.generated.h"

class ATargetPoint;
class APlayerStart;

USTRUCT(BlueprintType)
struct FWMissionPlacementMove
{
	GENERATED_BODY()

	/** 기존 위치·목표 ID·클래스를 보유하는 월드 액터다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	TObjectPtr<AActor> Subject;

	UPROPERTY(EditAnywhere, Category = "Placement")
	TObjectPtr<ATargetPoint> Anchor;
};

USTRUCT(BlueprintType)
struct FWMissionPlacementVariant
{
	GENERATED_BODY()

	/** 배열 순서를 바꿔도 시드 선택 순서는 이 ID로 유지한다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	FName VariantId = NAME_None;

	UPROPERTY(EditAnywhere, Category = "Placement")
	TArray<FWMissionPlacementMove> Moves;
};

/** 한 맵에서 함께 검증한 구조·전투·화재 위치 조합을 미션 시작 전에 적용한다. */
UCLASS()
class PROJECTW_API AWMissionSeedLayout : public AInfo
{
	GENERATED_BODY()

public:
	FName GetLayoutId() const { return LayoutId; }

	/** 진입·탈출을 유지하고 도달 가능한 배치만 한 번에 적용한다. */
	bool TryApply(int32 Seed, const AActor& Extraction) const;

private:
	UPROPERTY(EditAnywhere, Category = "Placement")
	FName LayoutId = NAME_None;

	/** 고정된 진입점에서 각 후보까지 이어지는 보행 경로를 확인한다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	TObjectPtr<APlayerStart> Entry;

	UPROPERTY(EditAnywhere, Category = "Placement", meta = (TitleProperty = "VariantId"))
	TArray<FWMissionPlacementVariant> Variants;
};
