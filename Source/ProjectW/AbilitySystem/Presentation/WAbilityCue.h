// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "WAbilityCue.generated.h"

class UNiagaraSystem;
class USoundBase;

/** 일회성 스킬 연출 정의. 같은 행에서 이펙트와 소리를 독립적으로 바꿀 수 있다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAbilityCueRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Cue")
	TObjectPtr<UNiagaraSystem> Effect;

	UPROPERTY(EditAnywhere, Category = "Cue", meta = (ClampMin = "0.01"))
	float EffectScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Cue")
	TObjectPtr<USoundBase> Sound;
};

namespace WAbilityCue
{
	/** 확정된 사건의 위치와 회전을 받아 연출만 재생한다. 행을 지정하지 않아도 게임 규칙은 진행된다. */
	void PlayBurst(const UObject* Context, const FDataTableRowHandle& Cue, const FVector& Location, const FRotator& Rotation);
}
