// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneDropProfile.h"
#include "Math/RandomStream.h"

TArray<FName> WRuneRewards::Roll(const FWRuneDropProfile& Profile, const FWItemCatalog& Catalog, int32 Seed)
{
	if (!Profile.MaterialCandidates.IsEmpty())
	{
		TArray<FName> Materials;
		for (FName Id : Profile.MaterialCandidates)
		{
			const auto* Definition = Catalog.Find(Id);
			if (Definition && Definition->bMaterial)
				Materials.AddUnique(Id);
		}
		Materials.Sort(FNameLexicalLess());
		return Materials;
	}
	double MaxChance = 0;
	for (const auto& Tier : Profile.RarityChances)
		if (Tier.Rarity >= EWRuneRarity::Common && Tier.Rarity <= EWRuneRarity::Legendary && FMath::IsFinite(Tier.Chance))
			MaxChance = FMath::Max(MaxChance, Tier.Chance);
	if (MaxChance <= 0)
		return {};
	TMap<EWRuneRarity, double> Chances;
	for (const auto& Tier : Profile.RarityChances)
	{
		if (Tier.Rarity >= EWRuneRarity::Common && Tier.Rarity <= EWRuneRarity::Legendary &&
			FMath::IsFinite(Tier.Chance) && Tier.Chance > 0)
			Chances.FindOrAdd(Tier.Rarity) += Tier.Chance / MaxChance;
	}
	double MaxWeight = 0;
	for (const auto& Entry : Profile.Entries)
	{
		const auto* Definition = Catalog.Find(Entry.RuneId);
		if (Definition && !Definition->Modifiers.IsEmpty() && Chances.Contains(Definition->Rarity) && FMath::IsFinite(Entry.Weight))
			MaxWeight = FMath::Max(MaxWeight, Entry.Weight);
	}
	if (MaxWeight <= 0)
		return {};
	TMap<FName, double> Weights;
	for (const auto& Entry : Profile.Entries)
	{
		const auto* Definition = Catalog.Find(Entry.RuneId);
		if (Definition && Definition->Rarity != EWRuneRarity::None && !Definition->Modifiers.IsEmpty() &&
			Chances.Contains(Definition->Rarity) && FMath::IsFinite(Entry.Weight) && Entry.Weight > 0)
			Weights.FindOrAdd(Entry.RuneId) += Entry.Weight / MaxWeight;
	}
	TArray<FName> Remaining;
	Weights.GetKeys(Remaining);
	Remaining.Sort(FNameLexicalLess());
	TArray<FName> Result;
	// 엔진 스트림의 [0,1) 값을 사용한다. 해시 순서·전역 RNG·하위 비트 나머지 연산에 의존하지 않는다.
	FRandomStream Random(Seed);
	while (Result.Num() < FMath::Clamp(Profile.CandidateCount, 3, 5) && !Remaining.IsEmpty())
	{
		TArray<double> TierWeights;
		double TotalChance = 0;
		for (int32 Tier = 1; Tier <= 4; ++Tier)
		{
			const auto Rarity = static_cast<EWRuneRarity>(Tier);
			const bool bAvailable = Remaining.ContainsByPredicate([&](FName Id) { return Catalog.Find(Id)->Rarity == Rarity; });
			const double Chance = bAvailable ? Chances.FindRef(Rarity) : 0;
			TierWeights.Add(Chance);
			TotalChance += Chance;
		}
		if (TotalChance <= 0 || !FMath::IsFinite(TotalChance))
			break;
		double Pick = Random.GetFraction() * TotalChance;
		int32 ChosenTier = 0;
		for (; ChosenTier < TierWeights.Num() - 1; ++ChosenTier)
		{
			if (Pick < TierWeights[ChosenTier])
				break;
			Pick -= TierWeights[ChosenTier];
		}
		const auto Rarity = static_cast<EWRuneRarity>(ChosenTier + 1);
		double TotalWeight = 0;
		TArray<FName> TierPool;
		for (FName Id : Remaining)
		{
			if (Catalog.Find(Id)->Rarity == Rarity)
			{
				TierPool.Add(Id);
				TotalWeight += Weights[Id];
			}
		}
		if (TierPool.IsEmpty() || !FMath::IsFinite(TotalWeight))
			break;
		Pick = Random.GetFraction() * TotalWeight;
		FName Chosen = TierPool.Last();
		for (FName Id : TierPool)
		{
			if (Pick < Weights[Id])
			{
				Chosen = Id;
				break;
			}
			Pick -= Weights[Id];
		}
		Result.Add(Chosen);
		Remaining.Remove(Chosen);
	}
	return Result;
}
