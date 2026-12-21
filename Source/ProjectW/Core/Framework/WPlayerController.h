// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class UWGameplayInputComponent;

/** 플레이어 컨트롤러 */
UCLASS()
class PROJECTW_API AWPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	AWPlayerController();

	bool TryGetCursorAimDirection(FVector& OutAimDirection) const;

	// 커서 위치 조회만 제공한다. 위치의 스킬 사거리·대상 규칙은 Ability가 결정한다.
	bool TryGetCursorAimLocation(FVector& OutAimLocation) const;

	/** 실제 표면 명중 위치만 제공한다. 바닥/오브젝트를 다루는 스킬의 범위·효과는 호출자가 판정한다. */
	bool TryGetCursorSurfaceHit(FHitResult& OutHit) const;
	
protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void UpdateCameraManager(float DeltaSeconds) override;
	
	/** 캐릭터가 마우스 커서 위치를 보도록 보간 회전 */
	void LookCursor();
	
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MainMappingContext;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	/** Shift를 누르는 동안만 달리기를 요청한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractionAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> BasicAttackAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SpecialAttackAction;

};
