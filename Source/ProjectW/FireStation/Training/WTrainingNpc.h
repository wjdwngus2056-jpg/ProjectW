// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "WTrainingNpc.generated.h"

class UWPlayerProgression;
class UStaticMeshComponent;
class UTextRenderComponent;

class UWStatusEffectComponent;

/** 합류 상태를 표시하는 거점 NPC. 현재 상호작용 세션만 소유하며 영구 습득은 진행도가 소유한다. */
UCLASS()
class PROJECTW_API AWTrainingNpc : public AActor, public IWInteractable
{
	GENERATED_BODY()

protected:
	/** 몸 전체와 부위별 상태 및 편집 오버라이드의 유일한 소유 참조다. */
	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;


public:
	AWTrainingNpc();
	virtual bool CanInteract(AActor* Interactor) const override;
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;

	/** 요청 당시 Pawn과 현재 Pawn·거리·거점·합류 조건을 실행 직전에 다시 확인한다. */
	bool IsTrainingSession(const APlayerController* Requester, FGuid Token) const;
	void EndTrainingSession(FGuid Token);

	UPROPERTY(EditAnywhere, Category="Training")
	FName NpcId;

	UPROPERTY(EditAnywhere, Category="Training", meta=(ClampMin="1"))
	float InteractionDistance = 220;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, Category="Training")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category="Training")
	TObjectPtr<UTextRenderComponent> NameLabel;

private:
	void RefreshRecruitment();
	TWeakObjectPtr<UWPlayerProgression> Progression;
	TWeakObjectPtr<APlayerController> SessionOwner;
	TWeakObjectPtr<APawn> SessionPawn;
	FGuid SessionId;
};
