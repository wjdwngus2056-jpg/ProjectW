// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WItemCatalog.h"

bool FWItemCatalog::Load(const UWItemSettings& Settings, FString& Error)
{
	Definitions.Empty();
	TMap<FName, FWResolvedItemDefinition> Candidate;
	auto Fail = [&Error](const FString& Message) { Error = Message; return false; };
	const UDataTable* Items = Settings.ItemTable.LoadSynchronous();
	if (!Items || Items->GetRowStruct() != FWItemDefinition::StaticStruct())
		return Fail(TEXT("일반 아이템 테이블의 행 형식이 잘못되었습니다."));
	for (FName Id : Items->GetRowNames())
	{
		const auto& Row = *Items->FindRow<FWItemDefinition>(Id, TEXT("ItemCatalog"));
		if (Id.IsNone() || Row.DisplayName.IsEmpty() || !FMath::IsFinite(Row.SuppressionBonus) || Row.SuppressionBonus < 0 ||
			(Row.SuppressionBonus > 0 && (!Row.RequiredFeature.IsValid() || Row.RequiredAbilityTags.IsEmpty())))
			return Fail(FString::Printf(TEXT("잘못된 일반 아이템 정의: %s"), *Id.ToString()));
		FWResolvedItemDefinition Definition;
		Definition.Item = Row;
		// 이전 프로젝트/에셋의 검증용 가산 경로도 동일 계산으로 이행한다.
		if (Row.SuppressionBonus > 0)
		{
			Definition.Rarity = EWRuneRarity::Common;
			Definition.TargetQuery = FGameplayTagQuery::MakeQuery_MatchAllTags(Row.RequiredAbilityTags);
			Definition.LegacyFeature = Row.RequiredFeature;
			Definition.Modifiers.Add({ EWAbilityStat::Suppression, EWStatOperation::Add, Row.SuppressionBonus });
		}
		Candidate.Add(Id, MoveTemp(Definition));
	}

	if (!Settings.MaterialTable.IsNull())
	{
		const auto* Table = Settings.MaterialTable.LoadSynchronous();
		if (!Table || Table->GetRowStruct() != FWItemDefinition::StaticStruct())
			return Fail(TEXT("Material table missing or wrong row type"));
		for (FName Id : Table->GetRowNames())
		{
			const auto& Row = *Table->FindRow<FWItemDefinition>(Id, TEXT("Materials"));
			if (Id.IsNone() || Candidate.Contains(Id) || Row.DisplayName.IsEmpty() || Row.Description.IsEmpty() ||
				Row.Icon.IsNull() || Row.Lifetime != EWItemLifetime::Mission || !Row.CompatibleSlotTypes.IsEmpty() || Row.SuppressionBonus != 0)
				return Fail(TEXT("Invalid/duplicate material: ") + Id.ToString());
			FWResolvedItemDefinition Definition;
			Definition.Item = Row;
			Definition.bMaterial = true;
			Candidate.Add(Id, MoveTemp(Definition));
		}
	}
	const TSoftObjectPtr<UDataTable> Tables[] = { Settings.CommonRuneTable, Settings.RareRuneTable, Settings.EpicRuneTable, Settings.LegendaryRuneTable };
	TArray<FWRuneTableSource> Sources;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tables); ++Index)
	{
		FWRuneTableSource Source;
		Source.Table = Tables[Index];
		Source.Rarity = static_cast<EWRuneRarity>(Index + 1);
		Source.Lifetime = EWItemLifetime::Mission;
		Sources.Add(Source);
	}
	Sources.Append(Settings.AdditionalRuneTables);
	for (const auto& Source : Sources)
	{
		if (Source.Rarity < EWRuneRarity::Common || Source.Rarity > EWRuneRarity::Legendary)
			return Fail(TEXT("Invalid rune tier"));
		const UDataTable* Table = Source.Table.LoadSynchronous();
		if (!Table || Table->GetRowStruct() != FWRuneDefinition::StaticStruct())
			return Fail(FString::Printf(TEXT("강화석 테이블 누락/행 형식 오류: %s"), *Source.Table.ToString()));
		for (FName Id : Table->GetRowNames())
		{
			const auto& Row = *Table->FindRow<FWRuneDefinition>(Id, TEXT("RuneCatalog"));
			if (Candidate.Contains(Id))
				return Fail(FString::Printf(TEXT("전체 테이블에서 중복된 아이템 ID: %s (%s)"), *Id.ToString(), *Table->GetPathName()));
			if (Id.IsNone() || Row.DisplayName.IsEmpty() || Row.Description.IsEmpty() || Row.Icon.IsNull() ||
				Row.TargetQuery.IsEmpty() || Row.TargetQuery.GetGameplayTagArray().IsEmpty() || Row.Modifiers.IsEmpty() ||
				Row.Modifiers.ContainsByPredicate([](const auto& M) { return !M.IsValid(); }))
				return Fail(FString::Printf(TEXT("강화석 표시/태그/스탯 정의 오류: %s (%s)"), *Id.ToString(), *Table->GetPathName()));
			FWResolvedItemDefinition Definition;
			Definition.Item.DisplayName = Row.DisplayName;
			Definition.Item.Description = Row.Description;
			Definition.Item.Icon = Row.Icon;
			Definition.Item.Lifetime = Source.Lifetime;
			Definition.Item.ItemTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Item.Type.Rune")));
			Definition.Item.CompatibleSlotTypes.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Type.Rune")));
			Definition.Rarity = Source.Rarity;
			Definition.TargetQuery = Row.TargetQuery;
			Definition.Modifiers = Row.Modifiers;
			Candidate.Add(Id, MoveTemp(Definition));
		}
	}
	// 실패한 일부 정의를 게시하지 않는다. 작은 정의는 포인터 대신 Actor 수명의 값으로 복사한다.
	Definitions = MoveTemp(Candidate);
	Error.Reset();
	return true;
}
