// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WFireAssetBuilder.generated.h"

class UMaterialInterface;
class UNiagaraEffectType;
class UNiagaraSystem;

/** Python에서 경량 화염 에셋을 구성하는 에디터 보조 도구. 런타임 판정에는 관여하지 않는다. */
UCLASS()
class PROJECTW_API UWFireAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 전달된 프로젝트 소유 시스템만 수정한다. 엔진 템플릿은 읽기 전용으로 복제한다. */
	UFUNCTION(BlueprintCallable, Category = "Fire|Development", meta = (DevelopmentOnly))
	static bool BuildFireSystem(UNiagaraSystem* System, UMaterialInterface* FlameMaterial,
		UMaterialInterface* SmokeMaterial, UMaterialInterface* EmberMaterial, UNiagaraEffectType* EffectType);

	/** 저장된 루프·바인딩을 재생 없이 확인할 수 있도록 에디터 진단을 반환한다. */
	UFUNCTION(BlueprintCallable, Category = "Fire|Development", meta = (DevelopmentOnly))
	static FString DescribeFireSystem(UNiagaraSystem* System);

	/** 에셋 미리보기·PIE의 실제 인스턴스를 읽어 입자 생성 여부를 확인한다. 재생 상태는 변경하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Fire|Development", meta = (DevelopmentOnly))
	static FString DescribeFireInstances(UNiagaraSystem* System);
};
