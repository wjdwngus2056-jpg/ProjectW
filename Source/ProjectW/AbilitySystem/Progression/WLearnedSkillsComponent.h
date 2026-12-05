// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WSkillTreeEffect.h"
#include "WLearnedSkillsComponent.generated.h"

class UWPlayerProgression;
class AController;

/** 캐릭터 수명의 적용 연결자. 영구 상태는 보유하지 않고 로컬 플레이어의 값을 구독한다. */
UCLASS()
class PROJECTW_API UWLearnedSkillsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWLearnedSkillsComponent();
	void BindToController(AController* Controller);
	void Unbind();
	float GetFirstAidBonus() const { return Benefits.FirstAidBonus; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Refresh();
	TWeakObjectPtr<UWPlayerProgression> Progression;
	FDelegateHandle ChangeHandle;
	FWSkillTreeBenefits Benefits;
};
