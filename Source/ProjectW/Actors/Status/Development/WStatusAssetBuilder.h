// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "WStatusAssetBuilder.generated.h"

class UBlueprint;
class UWStatusEffectComponent;
class UWStatusPart;

/** 현행 Blueprint의 공용 상태와 표면 부위를 편집한다. 저장은 호출자가 결정한다. */
UCLASS()
class PROJECTW_API UWStatusAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Status|Development")
	static int32 ConfigureBlueprint(UBlueprint* Blueprint);

	/** 같은 ID는 재사용하며 새 부위는 소유 컴포넌트 내부의 저장 가능한 템플릿으로 만든다. */
	UFUNCTION(BlueprintCallable, Category = "Status|Development")
	static UWStatusPart* AddPart(UWStatusEffectComponent* Owner, FName Id);
};
