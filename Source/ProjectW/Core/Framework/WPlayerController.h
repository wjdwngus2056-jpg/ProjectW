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
	
protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	
	/** 캐릭터가 마우스 커서 위치를 보도록 보간 회전 */
	void LookCursor();
	
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MainMappingContext;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractionAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> BasicAttackAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SpecialAttackAction;

	/** 고정 도구 입력 에셋 참조만 제공한다. 실행 규칙은 캐릭터의 담당 컴포넌트에 둔다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> SuppressionAction;
};
