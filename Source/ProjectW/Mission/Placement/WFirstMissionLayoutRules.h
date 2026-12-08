// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WFirstMissionLayoutRules.generated.h"

class UPCGComponent;
class UPCGGraph;
class UStaticMeshComponent;

/** 메시 피벗과 독립적인 실제 연결점이다. 원본 메시를 늘려 이음매를 숨기지 않는다. */
USTRUCT(BlueprintType)
struct FWMissionWallModule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Module")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, Category = "Module", meta = (MakeEditWidget))
	FVector Start = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Module", meta = (MakeEditWidget))
	FVector End = FVector(300, 0, 0);
};

USTRUCT(BlueprintType)
struct FWMissionDoorConnection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Entrance", meta = (MakeEditWidget))
	FVector Foot;

	UPROPERTY(EditAnywhere, Category = "Entrance", meta = (MakeEditWidget))
	FVector Threshold;
};

/** 건물은 기존 Actor와 부위별 화재를 유지하며, 로컬 출입구/외곽만 배치 입력으로 제공한다. */
USTRUCT(BlueprintType)
struct FWMissionRuleBuilding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building")
	TObjectPtr<AActor> Building;

	UPROPERTY(EditAnywhere, Category = "Building")
	FBox Footprint = FBox(FVector(-500, -400, 0), FVector(500, 400, 600));

	UPROPERTY(EditAnywhere, Category = "Building")
	TArray<FWMissionDoorConnection> Doors;
};

USTRUCT(BlueprintType)
struct FWMissionRuleSubject
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Subject")
	TObjectPtr<AActor> Subject;

	UPROPERTY(EditAnywhere, Category = "Subject")
	FVector YardOffset;
};

USTRUCT(BlueprintType)
struct FWMissionReservedRoute
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Route")
	TArray<FVector> Points;
};

/** 첫 구역의 건물→연결→부재→장식을 소유한다. 목표 집계와 미션 시작은 기존 GameMode 책임이다. */
UCLASS()
class PROJECTW_API AWFirstMissionLayoutRules : public AActor
{
	GENERATED_BODY()

public:
	AWFirstMissionLayoutRules();

	/** 준비 단계 또는 에디터 검토에서만 호출한다. 같은 설정과 시드는 같은 계획을 만든다. */
	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool GenerateLayout(int32 Seed);

	UFUNCTION(CallInEditor, Category = "Layout")
	void RebuildPreview();

	/** 저장된 계획의 출입구·보행 여유를 에디터 디버그 선으로 확인한다. */
	UFUNCTION(CallInEditor, Category = "Layout")
	void ShowConnections();

	/** 장식 완료까지 기다린 뒤에만 GameMode가 최신 NavMesh를 빌드한다. */
	bool PollGeometryReady();

	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool ValidateNavigation() const;
	const TArray<FWMissionRuleSubject>& GetSubjects() const { return Subjects; }

#if WITH_EDITOR
	/** commandlet 검토에서도 실제 PCG 작업을 완료한다. 플레이/목표 보고를 실행하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool FinishEditorDecoration();
#endif

private:
	UPROPERTY(EditAnywhere, Category = "Layout")
	int32 PreviewSeed = 0;

	/** 0=툇마루 주동, 1=점포, 2=창고. Actor의 화재 상태를 새로 만들지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Layout")
	TArray<FWMissionRuleBuilding> Buildings;

	UPROPERTY(EditAnywhere, Category = "Layout")
	TArray<FWMissionRuleSubject> Subjects;

	UPROPERTY(EditAnywhere, Category = "Modules")
	FWMissionWallModule Straight;

	UPROPERTY(EditAnywhere, Category = "Modules")
	FWMissionWallModule Corner;

	UPROPERTY(EditAnywhere, Category = "Modules")
	TObjectPtr<UStaticMesh> GateColumn;

	UPROPERTY(EditAnywhere, Category = "Modules")
	TObjectPtr<UStaticMesh> GateBeam;

	UPROPERTY(EditAnywhere, Category = "Modules")
	TObjectPtr<UStaticMesh> GateRoof;

	UPROPERTY(EditAnywhere, Category = "Modules")
	TObjectPtr<UStaticMesh> LanePaving;

	UPROPERTY(EditAnywhere, Category = "Modules")
	FVector GateBeamConnection = FVector(0, 0, 300);

	UPROPERTY(EditAnywhere, Category = "Modules")
	FVector GateRoofConnection = FVector(0, 0, 330);

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "1"))
	int32 MinimumWidthCells = 11;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "1"))
	int32 MaximumWidthCells = 12;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "1"))
	int32 DepthCells = 10;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "100"))
	float WalkingWidth = 250;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "0"))
	float CombatClearance = 100;

	UPROPERTY(EditAnywhere, Category = "Decoration")
	TArray<TObjectPtr<UStaticMesh>> DecorationMeshes;

	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (ClampMin = "0", ClampMax = "100"))
	int32 DecorationCount = 28;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector YardCenter;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector GateCenter;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector GateInward;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FWMissionReservedRoute> ReservedRoutes;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FVector> NavigationProbes;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FTransform> DecorationPoints;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<TObjectPtr<UStaticMeshComponent>> GeneratedMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Decoration")
	TObjectPtr<UPCGComponent> Decoration;

	UPROPERTY(Transient)
	TObjectPtr<UPCGGraph> RuntimeGraph;

	bool bPlanReady = false;
	bool bDecorationRequested = false;

	void AddMesh(UStaticMesh* Mesh, const FTransform& Transform, bool bRoof = false);
	void AddRoute(const TArray<FVector>& Points);
	void PrepareDecoration(int32 Seed, const FBox& YardBounds, const TArray<FBox>& Occupied);
};
