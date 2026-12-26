// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionLoopHUD.h"
#include "ProjectW/UI/Training/WTrainingUIBridge.h"
#include "WMissionUIBridge.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "ProjectW/UI/Inventory/WInventoryUIBridge.h"
#include "ProjectW/UI/Loadout/WBasicLoadoutUIBridge.h"
#include "ProjectW/UI/Rewards/WRuneRewardUIBridge.h"
#include "ProjectW/UI/Rewards/WSpellVariantUIBridge.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"

AWMissionLoopHUD::AWMissionLoopHUD()
{
	TrainingUI = CreateDefaultSubobject<UWTrainingUIBridge>(TEXT("TrainingUI"));
	MissionUI = CreateDefaultSubobject<UWMissionUIBridge>(TEXT("MissionUI"));
	MenuHost = CreateDefaultSubobject<UWMenuHost>(TEXT("MenuHost"));
	InventoryUI = CreateDefaultSubobject<UWInventoryUIBridge>(TEXT("InventoryUI"));
	BasicLoadoutUI = CreateDefaultSubobject<UWBasicLoadoutUIBridge>(TEXT("BasicLoadoutUI"));
	RuneRewardUI = CreateDefaultSubobject<UWRuneRewardUIBridge>(TEXT("RuneRewardUI"));
	SpellVariantUI = CreateDefaultSubobject<UWSpellVariantUIBridge>(TEXT("SpellVariantUI"));
}

void AWMissionLoopHUD::BeginPlay()
{
	Super::BeginPlay();
	MenuHost->Initialize(PlayerOwner);
	MissionUI->Initialize(PlayerOwner, MenuHost);
	InventoryUI->Initialize(PlayerOwner, MenuHost);
	BasicLoadoutUI->Initialize(PlayerOwner, MenuHost);
	RuneRewardUI->Initialize(PlayerOwner, MenuHost);
	SpellVariantUI->Initialize(PlayerOwner, MenuHost);
	TrainingUI->Initialize(PlayerOwner, MenuHost);
	MissionUI->OnLoadoutRequested.AddUObject(this, &ThisClass::ToggleLoadout);
	MissionUI->OnInventoryRequested.AddUObject(this, &ThisClass::ToggleInventory);
	MenuHost->OnClosed.AddUObject(this, &ThisClass::RestoreHUDInput);
	RestoreHUDInput();
	// Pawn 입력이 닫히거나 위젯 로드가 실패해도 복귀 요청은 남긴다.
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		EnableInput(PlayerOwner);
		// F는 공통 상호작용에도 전달한다. 복귀는 결과 상태에서만 기존 승인 경로가 수락한다.
		InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ThisClass::RequestReturn).bConsumeInput = false;
		InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ThisClass::ToggleInventory);
		InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ThisClass::ToggleLoadout);
	}
}

void AWMissionLoopHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	MissionUI->OnLoadoutRequested.RemoveAll(this);
	MissionUI->OnInventoryRequested.RemoveAll(this);
	MenuHost->OnClosed.RemoveAll(this);
	TrainingUI->Shutdown();
	MissionUI->Shutdown();
	RuneRewardUI->Shutdown();
	SpellVariantUI->Shutdown();
	InventoryUI->Shutdown();
	BasicLoadoutUI->Shutdown();
	MenuHost->Shutdown();
	Super::EndPlay(Reason);
}

void AWMissionLoopHUD::RequestReturn()
{
	MissionUI->RequestReturn();
}

void AWMissionLoopHUD::ToggleInventory()
{
	InventoryUI->ToggleInventory();
}

void AWMissionLoopHUD::ToggleLoadout()
{
	UE_LOG(LogTemp, Log, TEXT("HeartHUD Loadout requested through existing K route"));
	BasicLoadoutUI->ToggleLoadout();
}

void AWMissionLoopHUD::RestoreHUDInput()
{
	// 메뉴의 UIOnly·이동/회전 잠금은 MenuHost가 소유한다. 닫힌 뒤 HUD 입력만 복원한다.
	if (PlayerOwner && PlayerOwner->IsLocalController() && !MissionUI->HasResult() && !MenuHost->IsOpenOrLoading())
	{
		FInputModeGameAndUI Input;
		Input.SetHideCursorDuringCapture(false);
		Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerOwner->SetInputMode(Input);
	}
}
