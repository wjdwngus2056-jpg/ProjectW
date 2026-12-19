// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "ProjectW/AbilitySystem/Modifiers/WAbilityStats.h"
#include "ProjectW/AbilitySystem/Skill/WAreaPulseSettings.h"
#include "UObject/Object.h"
#include "WSpellVariantDefinition.generated.h"

class UWAbility;
class AWSpellVariantPickup;

/** 공통 볼트가 활성화 시 복사하는 유도 설정. 기본형과 AI는 명시하지 않으면 직진한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWBoltHomingSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1"))
	float AcquisitionRange = 1200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "90"))
	float HalfAngleDegrees = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1"))
	float Acceleration = 6000;

	bool IsValid() const;
};

/** 행 이름은 변주 ID다. 실행 클래스 미지정은 기본형 설정 복사, 지정은 해당 실행으로 교체한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSpellVariantDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName BaseAbilityId;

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
	FWBoltHomingSettings Homing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<UWAbility> ExecutionClass;

	/** 실행이 지원하는 수치만 보정한다. 원본 기본값과 진행 중 시전은 변경하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FWAbilityStatModifier> Modifiers;

	/** 지원하는 영역 실행만 수락한다. 기본값은 기존 단발 실행이다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FWAreaPulseSettings Area;
};

/** 출현 기회는 정의와 분리한다. 초회는 미션 시작 지점에 고정 후보 하나를 제공한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSpellVariantOffer : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MissionId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> Candidates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<AWSpellVariantPickup> PickupClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector StartOffset = FVector(130, 0, 0);

	/** 레이아웃이 현재 시도에서 확인한 공간 ID다. 미지정/이전 미션은 StartOffset을 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName PlacementAnchorId;
};

/** 정의 위치만 설정에 보관한다. 선택 상태는 Pawn과 SkillComponent가 미션 동안 소유한다. */
UCLASS(Config = Game, DefaultConfig)
class PROJECTW_API UWSpellVariantSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category = "Variants")
	TSoftObjectPtr<UDataTable> DefinitionTable;

	UPROPERTY(Config, EditAnywhere, Category = "Variants")
	TSoftObjectPtr<UDataTable> OfferTable;

	UPROPERTY(Config, EditAnywhere, Category = "Variants")
	TSoftObjectPtr<UDataTable> UpgradeTable;

	/** 후속 보상의 출현·후보는 강화 효과 정의와 별도로 편집한다. */
	UPROPERTY(Config, EditAnywhere, Category = "Variants")
	TSoftObjectPtr<UDataTable> UpgradeOfferTable;
};
