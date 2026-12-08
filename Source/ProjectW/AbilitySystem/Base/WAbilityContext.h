// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WAbilityContext.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogWSkills, Log, All);

/** 입력 자리와 스킬의 분류 태그는 별개입니다. */
UENUM(BlueprintType)
enum class EWAbilitySlot : uint8
{
	BasicAttack,
	SpecialAttack
};

UENUM(BlueprintType)
enum class EWAbilityState : uint8
{
	Idle,
	Preparing,
	Committed,
	Ending
};

enum class EWAbilityRequestStatus : uint8
{
	Accepted,
	Unavailable,
	EmptySlot,
	InvalidAim,
	InvalidDefinition,
	AlreadyActive,
	Cooldown,
	CustomConditionFailed
};

/** 수락은 실행 시작을 뜻합니다. 즉시 종료/취소 결과는 종료 알림으로 전달합니다. */
struct FWAbilityRequestResult
{
	EWAbilityRequestStatus Status = EWAbilityRequestStatus::Unavailable;
	uint64 ExecutionId = 0;

	bool IsAccepted() const { return Status == EWAbilityRequestStatus::Accepted; }
};

/** 입력·AI가 전달하는 조준 값이다. 스킬이 발사 지점에서 실제 명중을 판정한다. */
struct FWAbilityAim
{
	FVector AimDirection = FVector::ZeroVector;

	FVector AimLocation = FVector::ZeroVector;
	// 표면에 맞은 위치라면 바깥쪽 법선을 담는다. 일반 월드 좌표의 법선은 0이다.
	FVector AimSurfaceNormal = FVector::ZeroVector;
	bool bHasAimLocation = false;
	TWeakObjectPtr<AActor> TargetActor;

	bool Normalize();
};

DECLARE_DELEGATE_RetVal_OneParam(bool, FWReadAbilityAim, FWAbilityAim&);

struct FWAbilityContext : FWAbilityAim
{
	uint64 ExecutionId = 0;

	// 유지 입력이 필요한 실행만 호출한다. 요청자가 조준을 잃으면 false를 반환한다.
	TOptional<FWReadAbilityAim> AimSource;

	// 요청자가 지정한 유지 상한이다. 0이면 명시적인 해제나 취소까지 유지할 수 있다.
	float MaxHoldSeconds = 0.0f;
};
