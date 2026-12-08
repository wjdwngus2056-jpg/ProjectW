// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WFireSurfaceBuilder.generated.h"

class UBlueprint;
class UMaterialInterface;
class UNiagaraSystem;

/** 기존 블록아웃 건물의 메시·가연성·표현 연결을 에디터에서만 작성한다. 이후 편집은 저장 BP를 사용한다. */
UCLASS()
class PROJECTW_API UWFireSurfaceBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 기존 구역의 상태/표현 노드를 직접 제거한다. 비 Scene 컴포넌트에 자식 승격 API를 사용하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Fire|Development", meta = (DevelopmentOnly))
	static int32 ClearSurfaceBindings(UBlueprint* Blueprint);

	/** 지붕을 구간으로 나누고 기둥/지붕에 독립 상태를 연결한다. 벽·기단·보행 충돌의 연소 소실은 추가하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Fire|Development", meta = (DevelopmentOnly))
	static int32 ConfigureBuilding(UBlueprint* Blueprint, UMaterialInterface* Timber, UMaterialInterface* Roof, UNiagaraSystem* Flames,
		bool bIgniteFirstPost = false);
};
