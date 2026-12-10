// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "WItemDefinition.h"

/** 표시·지급·장착이 함께 쓰는 정의 복사본. 보유 개체나 영구 진행을 담지 않는다. */
struct PROJECTW_API FWResolvedItemDefinition
{
	FWItemDefinition Item;
	bool bMaterial = false;
	EWRuneRarity Rarity = EWRuneRarity::None;
	FGameplayTagQuery TargetQuery;
	FGameplayTag LegacyFeature;
	TArray<FWAbilityStatModifier> Modifiers;

	/** 보상 미리보기와 실제 장착 판정이 동일한 지원 조건을 쓴다. */
	bool Supports(const TArray<EWAbilityStat>& Stats, const FGameplayTagContainer& Features) const
	{
		return (!LegacyFeature.IsValid() || Features.HasTagExact(LegacyFeature)) &&
			!Modifiers.ContainsByPredicate([&Stats](const auto& M) { return !Stats.Contains(M.Stat); });
	}
};

/** 일반 아이템과 네 강화석 테이블을 한 ID 공간으로 검증한다. 중복은 덮어쓰지 않고 전체 로드를 거부한다. */
class PROJECTW_API FWItemCatalog
{
public:
	bool Load(const UWItemSettings& Settings, FString& Error);
	const FWResolvedItemDefinition* Find(FName Id) const { return Definitions.Find(Id); }
	int32 Num() const { return Definitions.Num(); }

private:
	TMap<FName, FWResolvedItemDefinition> Definitions;
};
