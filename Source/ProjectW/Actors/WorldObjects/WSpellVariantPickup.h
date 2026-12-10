// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "WSpellVariantPickup.generated.h"

/** 출발 지점의 변주 선택 오브젝트. 소유 Pawn의 미션 선택 컴포넌트에 요청만 전달한다. */
UCLASS(Blueprintable)
class PROJECTW_API AWSpellVariantPickup : public AActor, public IWInteractable
{
	GENERATED_BODY()

public:
	AWSpellVariantPickup();
	virtual bool CanInteract(AActor* Interactor) const override;
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;
	FGuid GetRewardId() const { return RewardId; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category = "Variant")
	FText InteractionText;

	UPROPERTY(VisibleAnywhere, Category = "Variant")
	TObjectPtr<class UStaticMeshComponent> Marker;

	/** 공통 F 후보의 SphereOverlap에만 노출한다. 이동/스킬 충돌은 차단하지 않는다. */
	UPROPERTY(VisibleAnywhere, Category = "Variant")
	TObjectPtr<class USphereComponent> InteractionBounds;

	UPROPERTY(VisibleAnywhere, Category = "Variant")
	TObjectPtr<class UPointLightComponent> Glow;

private:
	FGuid RewardId;
};
