// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "WAIAssetBuilder.generated.h"

class UBehaviorTree;
class UBlackboardData;
class ANavMeshBoundsVolume;

/** Python 콘텐츠 구성용 에디터 보조 기능. 런타임에서는 에셋을 생성하거나 규칙을 바꾸지 않는다. */
UCLASS()
class PROJECTW_API UWAIAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="AI|Development", meta=(DevelopmentOnly))
	static bool BuildPrototypeTree(UBehaviorTree* Tree, UBlackboardData* Board, const TArray<EWAIAction>& Priorities);

	/** 공통 경계/전투 프로토타입: 서비스와 관찰 중단 Decorator를 편집 가능한 엔진 BT로 작성한다. */
	UFUNCTION(BlueprintCallable, Category = "AI|Development", meta = (DevelopmentOnly))
	static bool BuildAwarenessTree(UBehaviorTree* Tree, UBlackboardData* Board);

	/** 볼륨 브러시·NavMesh를 실제 생성하고 빌드 완료 후 두 지점의 경로를 확인한다. */
	UFUNCTION(BlueprintCallable, Category="AI|Development", meta=(DevelopmentOnly))
	static bool BuildPrototypeNavigation(ANavMeshBoundsVolume* Bounds, FVector FullSize, FVector PathStart, FVector PathEnd, int32 MinimumPathPoints = 3);
};
