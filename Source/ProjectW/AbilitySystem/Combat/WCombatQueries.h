// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

/** AI의 후보 조회와 스킬의 실행 직전 재검증이 공유하는 읽기 전용 판정이다. */
namespace WCombatQueries
{
	bool IsLivingHostile(const AActor* Source, const AActor* Target);
	bool HasClearPath(const AActor* Source, const FVector& End, const AActor* Target = nullptr);
}
