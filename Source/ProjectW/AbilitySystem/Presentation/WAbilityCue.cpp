// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbilityCue.h"

#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

void WAbilityCue::PlayBurst(const UObject* Context, const FDataTableRowHandle& Cue, const FVector& Location, const FRotator& Rotation)
{
	if (Cue.IsNull() || !IsValid(Context) || Location.ContainsNaN() || Rotation.ContainsNaN())
	{
		return;
	}

	// 행의 에셋 참조는 테이블과 함께 로드되므로 명중 중 동기 로딩을 요청하지 않는다.
	const FWAbilityCueRow* Row = Cue.GetRow<FWAbilityCueRow>(TEXT("Skill presentation"));
	if (!Row)
	{
		return;
	}

	if (Row->Effect)
	{
		const float Scale = FMath::IsFinite(Row->EffectScale) ? FMath::Max(0.01f, Row->EffectScale) : 1.0f;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Context, Row->Effect, Location, Rotation, FVector(Scale), true, true,
			ENCPoolMethod::AutoRelease);
	}

	if (Row->Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(Context, Row->Sound, Location);
	}
}
