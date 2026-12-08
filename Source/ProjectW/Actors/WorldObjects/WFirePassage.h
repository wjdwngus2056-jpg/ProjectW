// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WFireSource.h"
#include "WFirePassage.generated.h"

class UBoxComponent;

/** 가연성 소품을 재사용하는 진압 통로. 화염 상태만 읽어 보행 충돌과 NavMesh 수정자를 함께 연다. */
UCLASS(Blueprintable)
class PROJECTW_API AWFirePassage : public AWFireSource
{
	GENERATED_BODY()

public:
	AWFirePassage();

protected:
	/** 에디터 배치와 새 플레이 모두 같은 초기 개폐 상태를 사용한다. */
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 불이 켜진 동안만 보행을 막는다. 물 볼트·커서·카메라는 실제 소품을 사용한다. */
	UPROPERTY(VisibleAnywhere, Category = "Fire|Passage")
	TObjectPtr<UBoxComponent> PassageBlocker;

private:
	/** 실행 중 상태는 FireState 소유다. 통로가 목표 보고나 미션 결과를 결정하지 않는다. */
	void RefreshPassage();
	void ApplyPassageState(bool bBurning, bool bBurnedOut);
};
