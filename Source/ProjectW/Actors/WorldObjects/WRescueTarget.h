// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "WRescueTarget.generated.h"

class UWMissionObjectiveComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

class UWStatusEffectComponent;

/** 시민 1명의 즉시 구조. 상태는 소유 목표 컴포넌트, 접근·구조 조건은 이 Actor가 담당한다. */
UCLASS()
class PROJECTW_API AWRescueTarget : public AActor, public IWInteractable
{
	GENERATED_BODY()

protected:
	/** 몸 전체와 부위별 상태 및 편집 오버라이드의 유일한 소유 참조다. */
	UPROPERTY(VisibleAnywhere, Category = "Status")
	TObjectPtr<UWStatusEffectComponent> StatusEffects;

public:
	AWRescueTarget();
	/** 유효한 같은 월드의 플레이어가 거리 안에 있고 미구조일 때만 가능하다. */
	virtual bool CanInteract(AActor* Interactor) const override;
	/** 실행 직전 재검증하고 최초 구조를 보고한다. 결과 확정·이동·HUD는 호출하지 않는다. */
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;
	UFUNCTION(BlueprintPure, Category = "Rescue")
	bool IsRescued() const;

	/** 미션이 검증한 지정 NPC의 표시 이름만 받는다. 합류·영구 저장은 미션이 결정한다. */
	void SetRecruitmentName(const FText& Name) { RecruitmentName = Name; }
protected:
	virtual void BeginPlay() override;
private:
	FText RecruitmentName;

	/** 도형·SOS/OK는 구조 상태 확인용 임시 표현이며 정식 시민 모델·피드백으로 교체한다. */
	void UpdateRescueVisuals();

	UPROPERTY(VisibleAnywhere, Category = "Rescue")
	TObjectPtr<UWMissionObjectiveComponent> Objective;

	UPROPERTY(VisibleAnywhere, Category = "Rescue")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Rescue")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Rescue")
	TObjectPtr<UTextRenderComponent> StatusText;

	UPROPERTY(EditAnywhere, Category = "Rescue", meta = (ClampMin = "1"))
	float InteractionDistance = 200.0f;
};
