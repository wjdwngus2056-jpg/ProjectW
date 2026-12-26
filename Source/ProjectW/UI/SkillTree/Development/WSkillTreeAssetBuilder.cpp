// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeAssetBuilder.h"

#if WITH_EDITOR
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorUtils.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#endif

// 저장된 Designer의 이름·타입·문구만 읽는다. 실행용 화면을 코드에서 생성하지 않는다.
TArray<FString> UWSkillTreeAssetBuilder::DescribeDesigner(UObject* Blueprint)
{
	TArray<FString> Result;
#if WITH_EDITOR
	if (const auto* BP = Cast<UWidgetBlueprint>(Blueprint); BP && BP->WidgetTree)
	{
		TArray<UWidget*> Widgets;
		BP->WidgetTree->GetAllWidgets(Widgets);
		for (const UWidget* Widget : Widgets)
		{
			const auto* Text = Cast<UTextBlock>(Widget);
			Result.Add(Widget->GetName() + TEXT("|") + Widget->GetClass()->GetName() + TEXT("|") +
				(Text ? Text->GetText().ToString() : FString()) +
				(Text ? TEXT("|Font=") + GetPathNameSafe(Text->GetFont().FontObject) : FString()));

		}
	}
#endif
	return Result;
}


bool UWSkillTreeAssetBuilder::ReplaceDesignerWidget(UObject* Blueprint, FName WidgetName, TSubclassOf<UWidget> WidgetClass)
{
#if WITH_EDITOR
	auto* BP = Cast<UWidgetBlueprint>(Blueprint);
	auto* Old = BP && BP->WidgetTree ? BP->WidgetTree->FindWidget(WidgetName) : nullptr;
	if (!Old || !WidgetClass)
		return false;
	if (Old->GetClass() == WidgetClass.Get())
		return true;
	// 엔진의 교체 절차로 바인딩 이름·기존 Canvas 슬롯과 편집 참조를 유지한다.
	FWidgetBlueprintEditorUtils::ReplaceWidgets(BP, { Old }, WidgetClass.Get(),
		FWidgetBlueprintEditorUtils::EReplaceWidgetNamingMethod::MaintainNameAndReferencesForUnmatchingClass);
	const auto* Replaced = BP->WidgetTree->FindWidget(WidgetName);
	return Replaced && Replaced->GetClass() == WidgetClass.Get();
#else
	return false;
#endif
}


bool UWSkillTreeAssetBuilder::ImportDisplayText(UObject* Table, const FString& SourceFile)
{
#if WITH_EDITOR
	if (auto* Strings = Cast<UStringTable>(Table))
	{
		Strings->Modify();
		Strings->GetMutableStringTable()->SetNamespace(TEXT("ProjectW.EnhancementUI"));
		return Strings->GetMutableStringTable()->ImportStringsFromCSVFile(SourceFile);
	}
#endif
	return false;
}


FString UWSkillTreeAssetBuilder::ExportDisplayText(UObject* Table)
{
#if WITH_EDITOR
	if (const auto* Strings = Cast<UStringTable>(Table))
		return Strings->GetStringTable()->ExportStringsToCSVString();
#endif
	return FString();
}
