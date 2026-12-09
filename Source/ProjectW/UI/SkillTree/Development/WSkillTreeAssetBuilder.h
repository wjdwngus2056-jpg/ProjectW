// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WSkillTreeAssetBuilder.generated.h"

/** 기존 스킬트리 WBP에 편집 가능한 Designer 계층을 최초 저장하는 에디터 보조 도구다. */
UCLASS()
class PROJECTW_API UWSkillTreeAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 빈 에셋에만 생성한다. 이미 편집한 Designer 계층은 덮어쓰지 않는다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static bool BuildDesigner(UObject* Blueprint, FName Kind, TSubclassOf<class UUserWidget> ChildTemplate);

	/** 저장 에셋의 이름·타입·정적 문구를 재로드 뒤 읽기 전용으로 확인한다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static TArray<FString> DescribeDesigner(UObject* Blueprint);
};
