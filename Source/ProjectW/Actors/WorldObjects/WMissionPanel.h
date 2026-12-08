// Copyright (C) 2026 TeamW. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "WMissionPanel.generated.h"

class UBoxComponent;

/** 상호작용한 플레이어에게 거점의 공통 미션 게시판을 열도록 요청한다. */
UCLASS()
class PROJECTW_API AWMissionPanel : public AActor, public IWInteractable
{
	GENERATED_BODY()

public:
	AWMissionPanel();

	virtual bool CanInteract(AActor* Interactor) const override;
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;

protected:
	/** 플레이어의 상호작용 후보 탐색에 사용되는 충돌 영역. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0"))
	float InteractionDistance = 200.0f;
};
