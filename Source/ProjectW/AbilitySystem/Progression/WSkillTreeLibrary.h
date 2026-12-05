// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WSkillTreeLibrary.generated.h"

class UDataTable;

/** 에디터 구성·진단도 런타임 구매와 같은 전체 그래프 검증을 사용한다. */
UCLASS()
class PROJECTW_API UWSkillTreeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="SkillTree")
	static bool ValidateTable(UDataTable* Table, TArray<FString>& Errors);
};
