// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "WMissionExtractionPoint.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/** 지정 지점의 상호작용 요청만 전달한다. 생존·등록·목표·거리·결과 판정은 GameMode가 소유한다. */
UCLASS(Blueprintable)
class PROJECTW_API AWMissionExtractionPoint : public AActor, public IWInteractable
{
	GENERATED_BODY()

public:
	AWMissionExtractionPoint();

	virtual bool CanInteract(AActor* Interactor) const override;
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;

	UPROPERTY(EditAnywhere, Category = "Mission|Extraction")
	FName ExtractionId = TEXT("StationExit");

	UPROPERTY(EditAnywhere, Category = "Mission|Extraction", meta = (ClampMin = "1.0"))
	float InteractionDistance = 250;

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Mission|Test Visual")
	TObjectPtr<UStaticMeshComponent> Marker;

	UPROPERTY(VisibleAnywhere, Category = "Mission|Test Visual")
	TObjectPtr<UTextRenderComponent> StatusText;
};
