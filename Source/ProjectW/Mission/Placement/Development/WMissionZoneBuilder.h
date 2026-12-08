// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WMissionZoneBuilder.generated.h"

class UBlueprint;

/** 에디터에서 기존 블록아웃 메시를 편집 가능한 구역 Blueprint로 묶는 일회성 작성 보조다. */
UCLASS()
class PROJECTW_API UWMissionZoneBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 원본 Actor는 보존하며 새 경로에만 작성한다. 런타임은 저장된 구역 에셋을 사용한다. */
	UFUNCTION(BlueprintCallable, Category = "Mission|Development", meta = (DevelopmentOnly))
	static UBlueprint* HarvestZone(const FString& AssetPath, const TArray<AActor*>& Actors);
};
