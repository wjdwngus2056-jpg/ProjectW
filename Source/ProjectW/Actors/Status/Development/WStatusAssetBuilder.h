// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "WStatusAssetBuilder.generated.h"

class UBlueprint;
class UWStatusEffectComponent;
class UWStatusPart;

/** 기존 저장 에셋만 이관한다. 맵 생성이나 런타임 읽기 호환을 제공하지 않는다. */
UCLASS()
class PROJECTW_API UWStatusAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Status|Development")
	static int32 MigrateBlueprint(UBlueprint* Blueprint);

	UFUNCTION(BlueprintCallable, Category = "Status|Development")
	static int32 MigrateActor(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "Status|Development")
	static UWStatusPart* AddPart(UWStatusEffectComponent* Owner, FName Id);
};
