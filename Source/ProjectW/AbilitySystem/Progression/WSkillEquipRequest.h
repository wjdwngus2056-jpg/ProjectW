// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WSkillEquipRequest.generated.h"

/** 습득 목록에서 끌기 시작한 값이다. 슬롯은 드롭 대상이 지정하고 소유자·세대는 도메인이 검증한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWLearnedSkillDrag
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid OwnerId;

	UPROPERTY(BlueprintReadOnly)
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly)
	FName NodeId;
};
