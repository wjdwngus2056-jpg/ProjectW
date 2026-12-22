// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WMissionLoopHUD.generated.h"

class UWMissionUIBridge;
class UWMenuHost;
class UWInventoryUIBridge;
class UWBasicLoadoutUIBridge;
class UWRuneRewardUIBridge;
class UWSpellVariantUIBridge;
class UWTrainingUIBridge;

/** 등록 UMG 화면과 로컬 UI 연결자의 수명·입력 진입점. 배치는 Designer가 소유한다. */
UCLASS()
class PROJECTW_API AWMissionLoopHUD : public AHUD
{
	GENERATED_BODY()
public:
	AWMissionLoopHUD();


protected:
	/** 결과로 캐릭터 입력이 막혀도 로컬 HUD의 복귀 입력은 유지한다. */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** 변주 선택도 기존 메뉴 입력 모드와 Designer 카드 화면을 사용한다. */
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UWSpellVariantUIBridge> SpellVariantUI;

	/** 엘리트 보상도 공용 메뉴 등록·입력 모드를 사용한다. */
	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWRuneRewardUIBridge> RuneRewardUI;

	/** 결과·요청자·중복 판정과 실제 이동은 GameMode에 맡긴다. */
	void RequestReturn();
	void ToggleInventory();
	void ToggleLoadout();
	/** 비어 있는 월드 클릭은 유지하고 HUD 버튼도 입력을 받을 수 있게 한다. */
	void RestoreHUDInput();

	/** 훈련은 NPC의 상호작용 요청만 구독한다. K 입력과 분리한다. */
	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWTrainingUIBridge> TrainingUI;

	/** 다음 스킬트리 화면도 같은 등록/메뉴 수명을 사용한다. */
	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWMenuHost> MenuHost;

	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWInventoryUIBridge> InventoryUI;

	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWBasicLoadoutUIBridge> BasicLoadoutUI;

	/** 월드/HUD와 같은 수명으로 구독과 화면을 정리한다. */
	UPROPERTY(VisibleAnywhere, Category="UI")
	TObjectPtr<UWMissionUIBridge> MissionUI;
};
