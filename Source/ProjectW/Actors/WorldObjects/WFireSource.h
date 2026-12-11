// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WFireSource.generated.h"

class UWStatusPart;
class UWStatusEffectComponent;
class UWFirePresentationComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UNiagaraComponent;

/** 가연성 컴포넌트를 조합한 테스트용 오브젝트·타일. 불·재 표현을 교체해도 판정은 컴포넌트에 남는다. */
UCLASS(Blueprintable)
class PROJECTW_API AWFireSource : public AActor
{
	GENERATED_BODY()

public:
	AWFireSource();

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetIntensity() const;

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsExtinguished() const;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;

	UPROPERTY(Transient)
	TObjectPtr<UWStatusPart> FirePart;

	/** 다른 Actor 계열에도 조합 가능한 화염·그을림 표시. 재 메시·충돌 처리는 호스트에 남긴다. */
	UPROPERTY(VisibleAnywhere, Category = "Fire|Presentation")
	TObjectPtr<UWFirePresentationComponent> FirePresentation;

	UPROPERTY(VisibleAnywhere, Category = "Fire|Test Visual")
	TObjectPtr<UStaticMeshComponent> Body;

	/** 화염 표현은 충돌을 갖지 않는다. 볼트는 실제 오브젝트 몸체에 명중해야 한다. */
	UPROPERTY(VisibleAnywhere, Category = "Fire|Test Visual")
	TObjectPtr<UStaticMeshComponent> FlameVisual;

	UPROPERTY(VisibleAnywhere, Category = "Fire|Test Visual")
	TObjectPtr<UStaticMeshComponent> AshVisual;

	/** 기존 BP와 호환되는 루프 연결점. 위치·강도·수명은 FirePresentation이 관리한다. */
	UPROPERTY(VisibleAnywhere, Category = "Fire|Presentation")
	TObjectPtr<UNiagaraComponent> FlameEffect;

	/** 같은 가연성 BP라도 레벨의 표면별로 재 머티리얼을 바꿀 수 있다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Presentation")
	TObjectPtr<UMaterialInterface> AshMaterial;

	/** 바닥은 연소 후에도 지지 충돌을 유지하고, 일반 소품은 몸체 대신 재 더미만 남긴다. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire|Test Visual")
	bool bGroundTile = false;

private:
	void UpdateAppearance();
};
