// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ProjectW/AbilitySystem/Progression/WSkillEquipRequest.h"
#include "ProjectW/AbilitySystem/Base/WAbilityContext.h"
#include "WSkillTreeUIBridge.generated.h"

class UWPlayerProgression;
class UWSkillTreeWidget;
class APlayerController;
class UWMenuHost;
class UWMenuWidget;

/** 공용 메뉴 수명의 연결자. 생성·포커스 정책을 재구현하지 않고 값과 요청만 연결한다. */
UCLASS()
class PROJECTW_API UWSkillTreeUIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UWSkillTreeUIBridge();
	void Initialize(APlayerController* OwnerController, UWMenuHost* Host);
	void Shutdown();
	void ToggleSkillTree();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void HandleOpened(FName ScreenId, UWMenuWidget* Menu);
	void HandleClosed();

	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void Refresh();
	void Purchase(FName NodeId);
	void Place(const FWLearnedSkillDrag& Request, FName Target, bool bHotbar);
	void SetKey(FName Target, FKey Key);
	TWeakObjectPtr<class UWInventoryComponent> Inventory;
	TWeakObjectPtr<class UWSkillComponent> Skills;
	TWeakObjectPtr<class UWHotbarInputComponent> HotbarInput;
	TWeakObjectPtr<UWPlayerProgression> Progression;
	TWeakObjectPtr<UWSkillTreeWidget> Widget;
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UWMenuHost> MenuHost;
	FDelegateHandle ChangeHandle;
	FText RequestStatus;
};
