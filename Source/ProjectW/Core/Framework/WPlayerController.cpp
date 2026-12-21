// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WPlayerController.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "ProjectW/Actors/Buildings/WRoofOcclusionSubsystem.h"

AWPlayerController::AWPlayerController()
	: MainMappingContext(nullptr),
	  MoveAction(nullptr),
	  InteractionAction(nullptr)
{
	bShowMouseCursor = true;
}

void AWPlayerController::BeginPlay()
{
	Super::BeginPlay();

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* LocalSubsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (MainMappingContext)
		{
			LocalSubsystem->AddMappingContext(MainMappingContext, 0);
		}
	}
}

void AWPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	LookCursor();
}

void AWPlayerController::LookCursor()
{
	// 메뉴/연출이 공통 회전 입력을 잠근 동안 커서 조준 Tick도 멈춘다. 화면 종류에는 의존하지 않는다.
	if (IsLookInputIgnored())
		return;
	FVector AimDirection;
	if (TryGetCursorAimDirection(AimDirection))
	{
		SetControlRotation(AimDirection.Rotation());
	}
}

void AWPlayerController::UpdateCameraManager(float DeltaSeconds)
{
	Super::UpdateCameraManager(DeltaSeconds);
	// 스프링암과 카메라 매니저의 보간이 끝난 실제 로컬 뷰를 전달한다.
	if (IsLocalPlayerController() && PlayerCameraManager)
	{
		GetWorld()->GetSubsystem<UWRoofOcclusionSubsystem>()->UpdateView(GetPawn(), *PlayerCameraManager, DeltaSeconds);
	}
}

bool AWPlayerController::TryGetCursorAimDirection(FVector& OutAimDirection) const
{
	FVector Point;

	if (!TryGetCursorAimLocation(Point))
		return false;

	const FVector Offset = Point - GetPawn()->GetActorLocation();

	if (Offset.SizeSquared2D() <= FMath::Square(30.0f))
		return false;

	OutAimDirection = Offset.GetSafeNormal2D();
	return true;
}

bool AWPlayerController::TryGetCursorAimLocation(FVector& OutAimLocation) const
{
	const APawn* PlayerPawn = GetPawn();
	if (!IsLocalPlayerController() || !PlayerPawn)
	{
		return false;
	}

	FVector Origin;
	FVector Direction;
	if (!DeprojectMousePositionToWorld(Origin, Direction) || FMath::IsNearlyZero(Direction.Z))
	{
		return false;
	}

	// 카메라 광선이 캐릭터 높이의 수평면과 만나는 지점을 구합니다.
	const FVector PawnLocation = PlayerPawn->GetActorLocation();
	const double AimDistance = (PawnLocation.Z - Origin.Z) / Direction.Z;
	if (!FMath::IsFinite(AimDistance) || AimDistance <= 0.0)
	{
		return false;
	}

	OutAimLocation = Origin + Direction * AimDistance;
	if (OutAimLocation.ContainsNaN())
	{
		return false;
	}

	return true;
}

bool AWPlayerController::TryGetCursorSurfaceHit(FHitResult& OutHit) const
{
	FVector Origin, Direction;
	if (!IsLocalPlayerController() || !GetPawn() || !DeprojectMousePositionToWorld(Origin, Direction))
		return false;

	return GetWorld()->GetSubsystem<UWRoofOcclusionSubsystem>()->TraceCursorSurface(*GetPawn(), Origin,
		Origin + Direction * 10000, OutHit);
}
