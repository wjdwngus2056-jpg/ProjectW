// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "ProjectW/AbilitySystem/Combat/WAbilityHitEffect.h"
#include "ProjectW/AbilitySystem/Modifiers/WAbilityStats.h"
#include "ProjectW/AbilitySystem/Skill/WAreaPulseSettings.h"
#include "WSpellUpgradeDefinition.generated.h"

/** 행 ID는 강화 ID다. 표시·대상 관계와 실제 지원 기능에 대한 설정을 편집한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSpellUpgradeDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SlotId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName BaseAbilityId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName VariantId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText TargetDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText EffectDescription;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText InputDescription;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWAbilityStatModifier> Modifiers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWAbilityHitEffect> HitEffects;

	/** 비어 있으면 원래 명중 연출을 사용한다. 판정 성공 여부와 독립적이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (RowType = "/Script/ProjectW.WAbilityCueRow"))
	FDataTableRowHandle ImpactCue;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FWAreaPulseUpgrade Area;
};

/** 입력 역할별 현재 출동의 확정 관계다. 저장/시전 중 설정과 분리한다. */
USTRUCT()
struct PROJECTW_API FWMissionSpellState
{
	GENERATED_BODY()

	UPROPERTY()
	FName BaseAbilityId;

	UPROPERTY()
	FName CircleId;

	UPROPERTY()
	FName VariantId;

	UPROPERTY()
	FName UpgradeId;

	UPROPERTY()
	FWSpellUpgradeDefinition Upgrade;
};
