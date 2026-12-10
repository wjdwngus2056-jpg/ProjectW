// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "WBasicSkillDefinition.generated.h"

class UWAbility;

/** 행 ID는 기본형 ID다. 학습 트리와 독립적으로 입력 역할·실행·써클 사용 자격을 정의한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWBasicSkillDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<UWAbility> AbilityClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName HotbarSlotId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bUsesCircle = true;

	/** 빈 값은 현재 공통 후보다. 향후 캐릭터 타입을 지정해도 선택·장착 경로는 동일하다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer AllowedCharacterTypes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName InitialCircleId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bInitiallySelected = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DisplayOrder = 0;
};
