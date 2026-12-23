// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WSkillTreeAssetBuilder.generated.h"

/** 기존 스킬트리와 공용 아이템 WBP에 편집 가능한 Designer 계층을 최초 저장한다. */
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

	/** 기존 이름·슬롯·참조를 보존한 채 Designer의 항목 템플릿만 교체한다. 에디터 전용이다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static bool ReplaceDesignerWidget(UObject* Blueprint, FName WidgetName, TSubclassOf<class UWidget> WidgetClass);

	/** 기존 Designer 배치를 보존하고 저장 불가능한 폰트·누락 카드 템플릿만 보강한다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static bool RepairDesignerReferences(UObject* Blueprint, TSubclassOf<class UUserWidget> NodeTemplate);

	/** 사용자 진행을 건드리지 않는 임시 월드에서 저장 위젯의 네 계열 표시를 확인한다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static TArray<FString> ValidateRuntimeDisplay(UObject* Blueprint, class UDataTable* NodeTable);

	/** 전투·진행 저장 없이 체력 사본과 테마 재설정 후 실제 브러시의 값을 검사한다. */
	UFUNCTION(BlueprintCallable, Category="UI|Development", meta=(DevelopmentOnly))
	static TArray<FString> ValidateHUDVitalsBinding(UObject* Blueprint);

	/** 기존 항목의 Designer 배치를 보존하며 태그 표시 연결점만 한 번 추가한다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static bool UpgradeRunePresentation(UObject* Blueprint, FName Kind);

	/** 플레이어용 정적 문구는 추적 CSV와 StringTable 에셋으로 관리한다. */
	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static bool ImportDisplayText(UObject* Table, const FString& SourceFile);

	UFUNCTION(BlueprintCallable, Category="SkillTree|Development", meta=(DevelopmentOnly))
	static FString ExportDisplayText(UObject* Table);
};
