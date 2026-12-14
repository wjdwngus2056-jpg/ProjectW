// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WAttackTelegraph.generated.h"

UENUM(BlueprintType)
enum class EWAttackShape : uint8
{
	Circle,
	Box,
	SweptSphere,
	Sector
};

UENUM(BlueprintType)
enum class EWAttackPhase : uint8
{
	Preparing,
	Active,
	Finished,
	Cancelled
};

/** 전투가 확정한 월드 범위다. 원/상자는 대상 Actor 중심을 검사하며 Z는 높이 허용 범위다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAttackFootprint
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	EWAttackShape Shape = EWAttackShape::Circle;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FVector Origin = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FRotator Rotation = FRotator::ZeroRotator;

	/** Circle: X=반경, Z=반높이. Box: XYZ=반크기. SweptSphere: X=비행 거리, Y=충돌 구 반경. Sector: X=반경, Y=반각, Z=반높이. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FVector Extent = FVector::ZeroVector;

	bool ContainsActorCenter(const FVector& Point) const;
};

/** 같은 소유자의 실행 ID와 예고 ID로 식별한다. 시간은 UWorld 게임 시간(일시정지 포함)이다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAttackTelegraph
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	TObjectPtr<AActor> Source = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FName AbilityId;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	int64 ExecutionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	int32 TelegraphId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FWAttackFootprint Footprint;

	/** 부분 진압 가능한 장판은 이 목록을 표시한다. 활성 상태에서 빈 목록은 남은 위험이 없다는 뜻이다. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	bool bUsesSubAreas = false;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	TArray<FWAttackFootprint> SubAreas;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	EWAttackPhase Phase = EWAttackPhase::Preparing;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	double StartedAt = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	double ActivatesAt = 0;

	/** 예정 종료 시각. 종료/취소 이벤트에서는 실제 종료 시각으로 바뀐다. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	double EndsAt = 0;

	/** 단발은 1. 연사 표시에서 최초 발동 이후의 반복 횟수와 간격을 사용한다. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	int32 RepeatCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	float RepeatInterval = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWAttackTelegraphChanged, const FWAttackTelegraph&, Telegraph);

namespace WAttackTelegraphDebug
{
	/** 개발 실행에서 명시적으로 켰을 때만 월드 선을 그린다. 최종 표시 에셋과 전투 판정을 소유하지 않는다. */
	void Draw(UWorld* World, const FWAttackTelegraph& Snapshot);
}
