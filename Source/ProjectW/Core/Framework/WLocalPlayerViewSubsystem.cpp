// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WLocalPlayerViewSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"

bool UWLocalPlayerViewSubsystem::TraceSurface(const APawn& Pawn, const FVector& Start, const FVector& End, FHitResult& OutHit) const
{
	// 등록된 선택기가 표면을 찾지 못한 경우도 그대로 반환해 가려진 지붕을 다시 맞히지 않는다.
	if (SurfaceTrace.IsBound())
	{
		return SurfaceTrace.Execute(Pawn, Start, End, OutHit);
	}
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CursorSurfaceAim), false, &Pawn);
	return GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
}
