// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "WMissionSeedLayout.generated.h"

class ATargetPoint;
class APlayerStart;
class AWFirstMissionLayoutRules;
class ACharacter;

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

	/** 외형과 충돌을 함께 이동하는 재사용 구역이다. 모든 후보가 같은 구역을 배치해야 한다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	TArray<FWMissionPlacementMove> ZoneMoves;
};

/** 미션 월드가 구역·목표 배치와 준비 상태를 소유한다. 경로 확인은 최신 NavMesh 빌드 뒤 별도로 한다. */
UCLASS()
class PROJECTW_API AWMissionSeedLayout : public AInfo
{
	GENERATED_BODY()

public:
	FName GetLayoutId() const { return LayoutId; }

	/** 구역과 목표를 한 번만 배치한다. 이 성공만으로 플레이를 열면 안 된다. */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	bool TryApply(int32 Seed, const AActor* Extraction);

	/** GameMode가 기하 등록·빌드 완료를 확인한 뒤 실제 배치 위치의 완전 경로를 검사한다. */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	bool ValidateAppliedNavigation() const;
	/** 규칙 조립과 PCG 장식이 끝나기 전에는 NavMesh 시작 빌드를 요청하지 않는다. */
	bool IsGeometryReady();

	/** 준비 단계에서 최신 기하를 확인한 뒤 한 번만 PlayerStart와 실제 Pawn의 위치/방향을 맞춘다. */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	bool PreparePlayerArrival(ACharacter* Player);

	/** 레이아웃이 확인한 기준점이다. 보상은 ID만 참조하며 현재 시도의 좌표를 복사한다. */
	UFUNCTION(BlueprintCallable, Category = "Placement")
	bool FindFlowAnchor(FName Id, FVector& Out) const;

	/** 배열 순서와 무관한 시드 재현/에디터 검토용 조회다. 잘못된 정의는 None을 반환한다. */
	UFUNCTION(BlueprintPure, Category = "Placement")
	FName SelectVariantId(int32 Seed) const;

private:
	UPROPERTY(EditAnywhere, Category = "Placement")
	FName LayoutId = NAME_None;

	/** 현재 시도의 진입점이다. 탈출 Actor의 위치와 독립적으로 검증한다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	TObjectPtr<APlayerStart> Entry;

	UPROPERTY(EditAnywhere, Category = "Placement", meta = (TitleProperty = "VariantId"))
	TArray<FWMissionPlacementVariant> Variants;

	/** 지정한 첫 구역은 완성된 조합 선택 대신 건물 우선 규칙을 실행한다. */
	UPROPERTY(EditAnywhere, Category = "Placement")
	TObjectPtr<AWFirstMissionLayoutRules> Rules;

	FName AppliedVariantId;
	TWeakObjectPtr<const AActor> AppliedExtraction;
	TMap<FName, FVector> AppliedFlowAnchors;
	bool bArrivalPrepared = false;
};
