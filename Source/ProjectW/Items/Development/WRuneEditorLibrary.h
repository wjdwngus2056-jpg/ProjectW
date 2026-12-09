// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "WRuneEditorLibrary.generated.h"

/** 최초 에셋 구성/저장본 검사 도구. 런타임은 저장된 DataTable만 읽는다. */
UCLASS()
class PROJECTW_API UWRuneEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Runes|Development", meta=(DevelopmentOnly))
	static FGameplayTagQuery MakeTargetQuery(const TArray<FName>& AllTags);

	/** 빈 문자열은 성공이다. 잘못된 정의/텍스처 참조를 정확한 ID와 함께 보고한다. */
	UFUNCTION(BlueprintCallable, Category="Runes|Development", meta=(DevelopmentOnly))
	static FString ValidateCatalog();
};
