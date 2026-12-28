// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WFirstMissionLayoutRules.generated.h"

class UPCGComponent;
class UPCGGraph;
class UStaticMeshComponent;
class UWStatusPart;
class UWStatusEffectComponent;
class UWFirePresentationComponent;
class UNiagaraSystem;
class UMaterialInterface;
class ACharacter;
class ANavigationData;
class UNavigationSystemV1;

/** 마당 또는 확정 도착 방향을 기준으로 편집하는 보행 기준점이다. 보상 획득 조건은 소유하지 않는다. */
USTRUCT(BlueprintType)
struct FWMissionFlowAnchor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Flow")
	FName AnchorId;

	UPROPERTY(EditAnywhere, Category = "Flow")
	bool bRelativeToArrival = false;

	/** X는 기준 방향의 가로다. Y는 마당에서 문 바깥, 도착점에서는 바라보는 방향이다. */
	UPROPERTY(EditAnywhere, Category = "Flow")
	FVector2D YardOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Flow", meta = (ClampMin = "0"))
	float SearchRadius = 600;

	UPROPERTY(EditAnywhere, Category = "Flow", meta = (ClampMin = "0"))
	float EncounterClearance = 650;

	/** 시작과 후속 지점을 같은 초입에 놓지 않기 위한 공간 조건이다. 목표/처치 잠금은 아니다. */
	UPROPERTY(EditAnywhere, Category = "Flow", meta = (ClampMin = "0"))
	float MinimumArrivalTravel = 1400;

	/** 접근 경로의 첫 교전 뒤이면서 마당까지 다음 교전이 남는 쉼터 후보만 사용한다. */
	UPROPERTY(EditAnywhere, Category = "Flow")
	bool bBetweenEncounters = false;
};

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

	UPROPERTY(EditAnywhere, Category = "Entrance")
	FVector Foot = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Entrance")
	FVector Threshold = FVector::ZeroVector;

	/** 지정하면 계단 끝 바깥의 골목/마당과 문 안쪽을 같은 축에 예약한다. 0은 기존 출입구 설정이다. */
	UPROPERTY(EditAnywhere, Category = "Entrance", meta = (ClampMin = "0"))
	float ApproachDistance = 0;

	UPROPERTY(EditAnywhere, Category = "Entrance", meta = (ClampMin = "0"))
	float InteriorDistance = 0;

	/** 문틀과 열린 문짝 사이의 최소 통과 폭이다. */
	UPROPERTY(EditAnywhere, Category = "Entrance", meta = (ClampMin = "0"))
	float ClearWidth = 0;

	FVector GetOutward() const { return (Foot - Threshold).GetSafeNormal2D(); }
	FVector GetApproach() const { return Foot + GetOutward() * ApproachDistance; }
	FVector GetInterior() const { return Threshold - GetOutward() * InteriorDistance; }
};

/** 건물은 기존 Actor와 부위별 화재를 유지하며, 로컬 출입구/외곽만 배치 입력으로 제공한다. */
USTRUCT(BlueprintType)
struct FWMissionRuleBuilding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building")
	TObjectPtr<AActor> Building;

	/** 제작자가 건물 자리를 먼저 정할 때 사용한다. 끄면 허용 범위에서 시드 후보를 탐색한다. */
	UPROPERTY(EditAnywhere, Category = "Building")
	bool bUseFixedPlacement = false;

	UPROPERTY(EditAnywhere, Category = "Building", meta = (EditCondition = "bUseFixedPlacement", MakeEditWidget))
	FTransform FixedPlacement = FTransform::Identity;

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
	FVector YardOffset = FVector::ZeroVector;

	/** 원본 목표·소품은 외곽 공간을 확보한다. 추가 무리는 완성된 기존 구역 안에서만 배치한다. */
	UPROPERTY(EditAnywhere, Category = "Subject")
	bool bExpandBoundary = true;

	/** 0이면 기존 배치다. 지정하면 기존 외곽/다른 대상 배치 후 이 대상만 빈 교전 공간으로 옮긴다. */
	UPROPERTY(EditAnywhere, Category = "Subject", meta = (ClampMin = "0"))
	float EncounterClearance = 0;

	UPROPERTY(EditAnywhere, Category = "Subject", meta = (EditCondition = "EncounterClearance > 0"))
	FVector2D EncounterYardOffset = FVector2D::ZeroVector;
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

	/** 경로 우회 여부와 별개로 관문 앞의 보행·회전 공간이 비어 있어야 한다. */
	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool ValidateGateApron() const;

	/** 에디터 저장/재조립 뒤에도 가연성 부위와 불연 벽의 명중 연결이 유지되는지 확인한다. */
	UFUNCTION(BlueprintCallable, Category = "Layout|Fire")
	bool ValidateGeneratedFireBindings() const;
	const TArray<FWMissionRuleSubject>& GetSubjects() const { return Subjects; }

	/** 최신 NavMesh에서 외곽 담장 대문의 바깥 접근로만 고른다. 적 거리와 보상 배치는 선정 조건이 아니다. */
	bool ResolveArrival(const ACharacter& Player, const FVector& OriginalEntry, FTransform& Out) const;
	bool UsesEntranceArrival() const { return bUseEntranceArrival; }
	/** 중심뿐 아니라 이동 캡슐의 수평 반경도 외곽 담장 밖에 있어야 한다. */
	bool IsOutsideBoundary(const FVector& Point, float Radius) const;
	const FVector& GetOuterGateCenter() const { return OuterGateCenter; }
	const FVector& GetOuterGateInward() const { return OuterGateInward; }
	float GetArrivalStandOff() const { return ArrivalStandOff; }

	/** 이름 없는 이전 보상은 이 조회를 사용하지 않는다. 공간 정의와 보상 후보/수명은 분리한다. */
	bool ResolveFlowAnchor(FName Id, const ACharacter& Player, const FTransform& Arrival, FVector& Out) const;
	const TArray<FWMissionFlowAnchor>& GetFlowAnchors() const { return FlowAnchors; }

#if WITH_EDITOR
	/** commandlet 검토에서도 실제 PCG 작업을 완료한다. 플레이/목표 보고를 실행하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool FinishEditorDecoration();

	/** 등록된 캐릭터의 실제 캡슐과 이동 설정으로 두 출입구의 충돌 및 길찾기를 확인한다. */
	UFUNCTION(BlueprintCallable, Category = "Layout")
	bool ValidateDoorTraversal(const ACharacter* Character) const;
#endif

private:
	UPROPERTY(EditAnywhere, Category = "Layout")
	int32 PreviewSeed = 0;

	/** 0=툇마루 주동, 1=점포, 2=창고. Actor의 화재 상태를 새로 만들지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Layout")
	TArray<FWMissionRuleBuilding> Buildings;

	UPROPERTY(EditAnywhere, Category = "Layout")
	TArray<FWMissionRuleSubject> Subjects;

	/** 기존 맵은 명시적으로 켜기 전까지 고정 PlayerStart를 유지한다. */
	UPROPERTY(EditAnywhere, Category = "Flow")
	bool bUseEntranceArrival = false;

	/** 외곽 대문으로부터 바깥쪽으로 떨어질 선호 거리다. */
	UPROPERTY(EditAnywhere, Category = "Flow", meta = (ClampMin = "200"))
	float ArrivalStandOff = 1000;

	/** 전투 위치를 공간 비교에만 사용한다. AI 활성화·목표 진행은 기존 소유자가 결정한다. */
	UPROPERTY(EditAnywhere, Category = "Flow")
	TArray<TObjectPtr<AActor>> FlowEncounters;

	/** 초반 사용 구간으로 셀 일반 적이다. 안전거리 검사는 엘리트를 포함한 전체 FlowEncounters를 쓴다. */
	UPROPERTY(EditAnywhere, Category = "Flow")
	TArray<TObjectPtr<AActor>> FlowOpeningEncounters;

	UPROPERTY(EditAnywhere, Category = "Flow", meta = (TitleProperty = "AnchorId"))
	TArray<FWMissionFlowAnchor> FlowAnchors;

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
	FVector GateBeamConnection = FVector(0, 0, 300);

	UPROPERTY(EditAnywhere, Category = "Modules")
	FVector GateRoofConnection = FVector(0, 0, 330);

	UPROPERTY(EditAnywhere, Category = "Rules")
	FBox BuildingPlacementBounds = FBox(FVector(-900, -1500, -10), FVector(4500, 3000, 800));

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "100"))
	float WalkingWidth = 250;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "0"))
	float CombatClearance = 100;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "250"))
	float GateApronDepth = 450;

	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "600"))
	float MainCourtDepth = 900;

	/** 끝에 코너가 하나인 벽은 150 + 300*n 길이로 연결한다. */
	UPROPERTY(EditAnywhere, Category = "Rules", meta = (ClampMin = "450"))
	float SideWallLength = 750;

	UPROPERTY(EditAnywhere, Category = "Decoration")
	TArray<TObjectPtr<UStaticMesh>> DecorationMeshes;

	UPROPERTY(EditAnywhere, Category = "Decoration", meta = (ClampMin = "0", ClampMax = "100"))
	int32 DecorationCount = 28;

	/** 원본 PBR을 보존한 그을림 재질이다. 담장·석재에는 적용하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire")
	TMap<TObjectPtr<UStaticMesh>, TObjectPtr<UMaterialInterface>> GateFireMaterials;

	UPROPERTY(EditAnywhere, Category = "Fire")
	TObjectPtr<UNiagaraSystem> GateFlames;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1"))
	float GateBurnResistance = 180;

	UPROPERTY(EditAnywhere, Category = "Fire")
	FWFireSpreadSettings GateSpread;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector YardCenter;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector GateCenter;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector GateInward;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FBox GateApron = FBox(ForceInit);

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FBox OuterGateApron = FBox(ForceInit);

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector OuterGateCenter = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	FVector OuterGateInward = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FVector> Perimeter;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FWMissionReservedRoute> ReservedRoutes;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FVector> NavigationProbes;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<FTransform> DecorationPoints;

	UPROPERTY(VisibleAnywhere, Category = "Preview")
	TArray<TObjectPtr<UStaticMeshComponent>> GeneratedMeshes;

	UPROPERTY(VisibleAnywhere, Category = "Preview|Fire")
	TArray<TObjectPtr<UWStatusPart>> GeneratedStatusParts;

	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;

	UPROPERTY(VisibleAnywhere, Category = "Preview|Fire")
	TArray<TObjectPtr<UWFirePresentationComponent>> GeneratedFirePresentations;

	UPROPERTY(VisibleAnywhere, Category = "Decoration")
	TObjectPtr<UPCGComponent> Decoration;

	UPROPERTY(Transient)
	TObjectPtr<UPCGGraph> RuntimeGraph;

	bool bPlanReady = false;
	bool bDecorationRequested = false;

	void AddMesh(UStaticMesh* Mesh, const FTransform& Transform, bool bRoof = false, bool bCombustible = false);
	void AddRoute(const TArray<FVector>& Points);
	void PrepareDecoration(int32 Seed, const FBox& YardBounds, const TArray<FBox>& Occupied);
	bool ValidateDoorPaths(const UNavigationSystemV1& Nav, const ANavigationData& Data) const;
};
