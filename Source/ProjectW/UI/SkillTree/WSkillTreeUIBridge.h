// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WSkillTreeUIBridge.generated.h"

class UWPlayerProgression;
class UWSkillTreeWidget;
class APlayerController;

/** 공용 메뉴 수명의 연결자. 생성·포커스 정책을 재구현하지 않고 값과 요청만 연결한다. */
UCLASS()
class PROJECTW_API UWSkillTreeUIBridge : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(APlayerController* Controller, UWSkillTreeWidget* Screen);
	void Shutdown();

private:
	void Refresh();
	void Purchase(FName NodeId);
	void Equip(FName NodeId);
	TWeakObjectPtr<UWPlayerProgression> Progression;
	TWeakObjectPtr<UWSkillTreeWidget> Widget;
	FDelegateHandle ChangeHandle;
	FText RequestStatus;
};
