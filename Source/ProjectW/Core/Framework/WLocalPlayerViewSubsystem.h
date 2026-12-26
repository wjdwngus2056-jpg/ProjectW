// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WLocalPlayerViewSubsystem.generated.h"

class APawn;
class APlayerCameraManager;
struct FHitResult;

/** 월드 내 로컬 카메라의 확정 시점과 화면 표면 조준을 기능 시스템에 연결한다. */
UCLASS()
class PROJECTW_API UWLocalPlayerViewSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCameraUpdated, APawn*, const APlayerCameraManager&, float);
	DECLARE_DELEGATE_RetVal_FourParams(bool, FSurfaceTrace, const APawn&, const FVector&, const FVector&, FHitResult&);

	// 컨트롤러가 이번 프레임의 실제 POV를 확정한 뒤 알린다. Pawn은 비어 있을 수 있다.
	FOnCameraUpdated OnCameraUpdated;

	// 월드의 표면 선택 기능이 등록한다. 등록 전후에는 기본 가시성 트레이스를 쓴다.
	FSurfaceTrace SurfaceTrace;

	bool TraceSurface(const APawn& Pawn, const FVector& Start, const FVector& End, FHitResult& OutHit) const;
};
