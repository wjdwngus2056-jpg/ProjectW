// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WFireSource.generated.h"

class UWFireStateComponent;
class UWMissionObjectiveComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** 진압 대상의 상태·목표 연결. 테스트용 도형은 호스/마법/화재 이펙트로 교체한다. */
UCLASS(Blueprintable)
class PROJECTW_API AWFireSource : public AActor
{
	GENERATED_BODY()

public:
	AWFireSource();

	bool CanSuppress() const;
	bool TrySuppress(float Amount);

	UFUNCTION(BlueprintPure, Category = "Fire")
	float GetIntensity() const;

	UFUNCTION(BlueprintPure, Category = "Fire")
	bool IsExtinguished() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UWFireStateComponent> FireState;

	UPROPERTY(VisibleAnywhere, Category = "Mission")
	TObjectPtr<UWMissionObjectiveComponent> Objective;

	UPROPERTY(VisibleAnywhere, Category = "Fire|Test Visual")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Fire|Test Visual")
	TObjectPtr<UTextRenderComponent> StatusText;

private:
	void UpdateTestVisual();
};
