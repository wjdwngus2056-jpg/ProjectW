// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "WProgressionState.h"

/** 두 독립 사본 중 가장 최신의 완전한 기록만 읽는다. 한 사본을 쓰는 동안 이전 사본은 보존한다. */
class PROJECTW_API FWProgressionSaveStore
{
public:
	static bool Load(const FString& Slot, FWProgressionState& State, int64& Revision, FString& Error);
	static bool Save(const FString& Slot, const FWProgressionState& State, int64 Revision, FString& Error);
};
