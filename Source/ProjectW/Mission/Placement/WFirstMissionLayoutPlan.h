// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"

struct FWMissionRuleBuilding;
struct FWMissionRuleSubject;

/** Actor를 변경하지 않는 첫 구역의 공간 계획 결과다. 모듈 조립/화재/목표 상태는 포함하지 않는다. */
struct FWFirstMissionLayoutPlan
{
	TArray<FTransform> Buildings;
	TArray<FBox> Occupied;
	TArray<FBox> DoorApproaches;
	TArray<FVector> Subjects;
	TArray<FVector> Perimeter;
	TArray<FVector> InnerWall;
	FVector Yard = FVector::ZeroVector;
	FVector Gate = FVector::ZeroVector;
	FVector Inward = FVector::ZeroVector;
	FVector OuterGate = FVector::ZeroVector;
	FVector OuterInward = FVector::ZeroVector;
	FBox Apron = FBox(ForceInit);
	FBox OuterApron = FBox(ForceInit);
	FBox Bounds = FBox(ForceInit);
	int32 InnerGateIndex = 0;
	int32 OuterGateSide = 0;
	int32 OuterGateIndex = 0;
};

/** 동일 입력/시드는 후보 탐색 순서까지 재현한다. 건물 후보가 먼저이며 외곽은 그 결과에서 만든다. */
bool MakeFirstMissionLayoutPlan(const TArray<FWMissionRuleBuilding>& Buildings,
	const TArray<FWMissionRuleSubject>& Subjects, int32 Seed, const FBox& PlacementBounds,
	float Unit, float WalkingWidth, float ApronDepth, float ExtraClearance,
	float CourtDepth, float SideLength, FWFirstMissionLayoutPlan& Out);

bool IsInsideMissionPerimeter(const FVector& Point, const TArray<FVector>& Perimeter);
