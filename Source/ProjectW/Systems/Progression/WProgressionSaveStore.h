// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WProgressionState.h"

/** 두 독립 사본 중 가장 최신의 완전한 기록만 읽는다. 한 사본을 쓰는 동안 이전 사본은 보존한다. */
class PROJECTW_API FWProgressionSaveStore
{
public:
#if WITH_DEV_AUTOMATION_TESTS
	/** 집중 경계 검사만 사용하는 저장 실패 주입. 일반 실행에서는 false다. */
	static bool bFailSavesForTests;
#endif
	static bool Load(const FString& Slot, FWProgressionState& State, int64& Revision, FString& Error);
	static bool Save(const FString& Slot, const FWProgressionState& State, int64 Revision, FString& Error);
};
