// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WEnhancementPresentation.h"
#include "Internationalization/StringTable.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"

FText WEnhancementPresentation::Text(const FString& Key)
{
	const auto* Table = GetDefault<UWEnhancementUISettings>()->TextTable.LoadSynchronous();
	return Table ? FText::FromStringTable(Table->GetStringTableId(), Key) : FText::GetEmpty();
}

namespace
{
	FText TagName(const FGameplayTag& Tag)
	{
		const auto* Table = GetDefault<UWEnhancementUISettings>()->TagDisplayTable.LoadSynchronous();
		const auto* Row = Table && Table->GetRowStruct() == FWGameplayTagDisplay::StaticStruct() ?
			Table->FindRow<FWGameplayTagDisplay>(Tag.GetTagName(), TEXT("Tag display"), false) : nullptr;
		// 새 태그의 표시 사전이 빠져도 서로 다른 태그를 같은 이름으로 오인시키지 않는다.
		return Row ? Row->DisplayName : FText::FromName(Tag.GetTagName());
	}

	FText TagChip(const FGameplayTag& Tag)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Tag"), TagName(Tag));
		return FText::Format(WEnhancementPresentation::Text(TEXT("TagChip")), Args);
	}

	FText QueryExpression(const FGameplayTagQueryExpression& Expr)
	{
		TArray<FText> Parts;
		for (const auto& Tag : Expr.TagSet)
			Parts.Add(TagChip(Tag));
		for (const auto& Child : Expr.ExprSet)
			Parts.Add(QueryExpression(Child));
		FString Key;
		// All/Any/None과 중첩을 보존한다. 사전의 태그 목록만 나열해 AND 조건처럼 표시하지 않는다.
		switch (Expr.ExprType)
		{
		case EGameplayTagQueryExprType::AllTagsMatch:
		case EGameplayTagQueryExprType::AllExprMatch: Key = TEXT("Query.All"); break;
		case EGameplayTagQueryExprType::AnyTagsMatch:
		case EGameplayTagQueryExprType::AnyExprMatch: Key = TEXT("Query.Any"); break;
		case EGameplayTagQueryExprType::NoTagsMatch:
		case EGameplayTagQueryExprType::NoExprMatch: Key = TEXT("Query.None"); break;
		case EGameplayTagQueryExprType::AllTagsExactMatch: Key = TEXT("Query.AllExact"); break;
		case EGameplayTagQueryExprType::AnyTagsExactMatch: Key = TEXT("Query.AnyExact"); break;
		default: return WEnhancementPresentation::Text(TEXT("Query.Empty"));
		}
		FFormatNamedArguments Args;
		Args.Add(TEXT("Tags"), FText::Join(WEnhancementPresentation::Text(TEXT("Separator")), Parts));
		return FText::Format(WEnhancementPresentation::Text(Key), Args);
	}

	FText StatName(EWAbilityStat Stat)
	{
		return WEnhancementPresentation::Text(TEXT("Stat.") + StaticEnum<EWAbilityStat>()->GetNameStringByValue(static_cast<int64>(Stat)));
	}
}

FText WEnhancementPresentation::Tags(const FGameplayTagContainer& Tags)
{
	TArray<FText> Names;
	for (const auto& Tag : Tags)
		Names.Add(TagChip(Tag));
	return FText::Join(Text(TEXT("TagSeparator")), Names);
}

FText WEnhancementPresentation::Query(const FGameplayTagQuery& Query)
{
	if (Query.IsEmpty())
		return FText::GetEmpty();
	FGameplayTagQueryExpression Expr;
	Query.GetQueryExpr(Expr);
	return QueryExpression(Expr);
}

FText WEnhancementPresentation::Stats(const TArray<EWAbilityStat>& Stats)
{
	TArray<FText> Names;
	for (auto Stat : Stats)
		Names.Add(StatName(Stat));
	return FText::Join(Text(TEXT("Separator")), Names);
}

FText WEnhancementPresentation::State(EWRuneEffectState State)
{
	return State == EWRuneEffectState::None ? FText::GetEmpty() :
		Text(TEXT("State.") + StaticEnum<EWRuneEffectState>()->GetNameStringByValue(static_cast<int64>(State)));
}

FText WEnhancementPresentation::RuneTooltip(const FWItemSlotView& Item)
{
	if (Item.Modifiers.IsEmpty())
		return Item.Description;
	FFormatNamedArguments Args;
	Args.Add(TEXT("Description"), Item.Description);
	Args.Add(TEXT("Conditions"), Query(Item.TargetQuery));
	Args.Add(TEXT("Modifiers"), Modifiers(Item.Modifiers));
	Args.Add(TEXT("State"), State(Item.EffectState));
	return FText::Format(Text(TEXT("RuneTooltip")), Args);
}

FText WEnhancementPresentation::Modifiers(const TArray<FWAbilityStatModifier>& Values)
{
	TArray<FText> Effects;
	FNumberFormattingOptions Numbers;
	Numbers.SetAlwaysSign(true);
	Numbers.SetMaximumFractionalDigits(2);
	for (const auto& Modifier : Values)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Stat"), StatName(Modifier.Stat));
		Args.Add(TEXT("Value"), Modifier.Operation == EWStatOperation::Ratio ?
			FText::AsPercent(Modifier.Value, &Numbers) : FText::AsNumber(Modifier.Value, &Numbers));
		Effects.Add(FText::Format(Text(TEXT("Modifier")), Args));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Effects);
}

FText WEnhancementPresentation::SkillTooltip(const UWAbility& Ability, const FText& Description)
{
	FFormatNamedArguments Args;
	Args.Add(TEXT("Description"), Description);
	Args.Add(TEXT("Tags"), Tags(Ability.GetAbilityTags()));
	Args.Add(TEXT("Stats"), Stats(Ability.GetSupportedStats()));
	return FText::Format(Text(TEXT("SkillTooltip")), Args);
}
