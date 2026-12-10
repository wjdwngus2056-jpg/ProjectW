// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "ProjectW/Items/Data/WItemCatalog.h"
#include "WRuneDropProfile.generated.h"

class AWRuneRewardPickup;

USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneRarityChance
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWRuneRarity Rarity = EWRuneRarity::Common;

	/** 출처별 상대 확률. 0은 제외이며 남은 유효 등급끼리 재정규화한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0"))
	double Chance = 1;
};

USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneDropEntry
{
	GENERATED_BODY()

	/** 네 등급 정의 테이블 전체에서 고유한 강화석 ID. 등급을 여기에 중복 기록하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName RuneId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0"))
	double Weight = 1;
};

/** 엘리트 등 보상 출처의 검증용 조정값. 정의·추첨과 보유/장착 상태를 분리한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWRuneDropProfile : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="3", ClampMax="5"))
	int32 CandidateCount = 3;

	/** 미가공 재료 선택 출처. 지정하면 기존 등급 추첨 대신 이 고정 후보만 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> MaterialCandidates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWRuneRarityChance> RarityChances;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWRuneDropEntry> Entries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<AWRuneRewardPickup> PickupClass;
};

/** 같은 정의·시드에는 같은 후보를 반환한다. UI를 열거나 닫아도 재추첨하지 않는다. */
namespace WRuneRewards
{
	PROJECTW_API TArray<FName> Roll(const FWRuneDropProfile& Profile, const FWItemCatalog& Catalog, int32 Seed);
}
