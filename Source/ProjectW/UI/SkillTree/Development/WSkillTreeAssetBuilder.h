// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WSkillTreeAssetBuilder.generated.h"

/** 현재 UMG의 Designer 조회·교체와 StringTable 편집만 제공하는 에디터 도구다. */
UCLASS()
class PROJECTW_API UWSkillTreeAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 저장 에셋의 이름·타입·정적 문구를 재로드 뒤 읽기 전용으로 확인한다. */
	UFUNCTION(BlueprintCallable, Category="UI|Editor", meta=(DevelopmentOnly))
	static TArray<FString> DescribeDesigner(UObject* Blueprint);

	/** 기존 이름·슬롯·참조를 보존한 채 Designer의 항목 템플릿만 교체한다. 에디터 전용이다. */
	UFUNCTION(BlueprintCallable, Category="UI|Editor", meta=(DevelopmentOnly))
	static bool ReplaceDesignerWidget(UObject* Blueprint, FName WidgetName, TSubclassOf<class UWidget> WidgetClass);

	/** 플레이어용 정적 문구는 추적 CSV와 StringTable 에셋으로 관리한다. */
	UFUNCTION(BlueprintCallable, Category="UI|Editor", meta=(DevelopmentOnly))
	static bool ImportDisplayText(UObject* Table, const FString& SourceFile);

	UFUNCTION(BlueprintCallable, Category="UI|Editor", meta=(DevelopmentOnly))
	static FString ExportDisplayText(UObject* Table);
};
