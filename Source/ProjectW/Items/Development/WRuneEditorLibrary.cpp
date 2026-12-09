// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneEditorLibrary.h"
#include "ProjectW/Items/Data/WItemCatalog.h"
#include "Engine/Texture2D.h"

FGameplayTagQuery UWRuneEditorLibrary::MakeTargetQuery(const TArray<FName>& AllTags)
{
	FGameplayTagContainer Tags;
#if WITH_EDITOR
	for (FName Name : AllTags)
		Tags.AddTag(FGameplayTag::RequestGameplayTag(Name));
#endif
	return Tags.IsEmpty() ? FGameplayTagQuery() : FGameplayTagQuery::MakeQuery_MatchAllTags(Tags);
}

FString UWRuneEditorLibrary::ValidateCatalog()
{
#if WITH_EDITOR
	FWItemCatalog Catalog;
	FString Error;
	const UWItemSettings* Settings = GetDefault<UWItemSettings>();
	if (!Catalog.Load(*Settings, Error))
		return Error;
	const TSoftObjectPtr<UDataTable> Tables[] = { Settings->CommonRuneTable, Settings->RareRuneTable, Settings->EpicRuneTable, Settings->LegendaryRuneTable };
	for (const auto& Ref : Tables)
	{
		const UDataTable* Table = Ref.LoadSynchronous();
		for (FName Id : Table->GetRowNames())
		{
			if (!Catalog.Find(Id)->Item.Icon.LoadSynchronous())
				return FString::Printf(TEXT("아이콘 텍스처를 로드할 수 없습니다: %s"), *Id.ToString());
		}
	}
	return FString();
#else
	return TEXT("Editor only");
#endif
}
