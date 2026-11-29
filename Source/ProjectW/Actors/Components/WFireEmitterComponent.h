// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WFireEmitterComponent.generated.h"

/** 움직이는 화염 몬스터 등에 조합하는 발화원. AI 활성 수명은 소유자가 전달한다. */
UCLASS(ClassGroup = (Fire), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWFireEmitterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireEmitterComponent();
	void SetEmissionEnabled(bool bEnabled);

	UPROPERTY(EditAnywhere, Category = "Fire")
	FWFireSpreadSettings SpreadSettings;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	float SpreadElapsed = 0;
};
