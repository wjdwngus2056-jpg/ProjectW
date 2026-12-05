// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMenuHost.h"

#include "WMenuWidget.h"
#include "WUIScreenDefinition.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"

void UWMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
}

void UWMenuWidget::RequestClose()
{
	OnCloseRequested.Broadcast();
}

FReply UWMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::I)
	{
		RequestClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

UWMenuHost::UWMenuHost()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWMenuHost::Initialize(APlayerController* OwnerController)
{
	Shutdown();
	if (IsValid(OwnerController) && OwnerController->IsLocalController() && OwnerController->GetWorld() == GetWorld())
		Controller = OwnerController;
}

bool UWMenuHost::IsCurrent(uint64 Token) const
{
	return Token == Generation && !ActiveId.IsNone() && Controller.IsValid() && Controller->GetWorld() == GetWorld();
}

void UWMenuHost::OpenMenu(FName ScreenId, TSubclassOf<UWMenuWidget> Contract)
{
	CloseMenu();
	if (!Controller.IsValid() || ScreenId.IsNone() || !Contract)
		return;
	ActiveId = ScreenId;
	const uint64 Token = ++Generation;
	const auto Path = GetDefault<UWUIScreenSettings>()->ScreenTable.ToSoftObjectPath();
	// 등록/클래스 로드 중 닫기와 Pawn 교체는 세대를 바꾼다. 늦은 콜백은 화면을 다시 열 수 없다.
	RegistryLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path,
		FStreamableDelegate::CreateWeakLambda(this, [this, Token, Path, Contract]()
	{
		if (!IsCurrent(Token))
			return;
		Registry = Cast<UDataTable>(Path.ResolveObject());
		if (!Registry || Registry->GetRowStruct() != FWUIScreenDefinition::StaticStruct())
		{
			Fail(TEXT("메뉴 등록 테이블을 로드하지 못했습니다."));
			return;
		}
		LoadWidget(Token, Contract);
	}));
	if (!RegistryLoad)
		Fail(TEXT("메뉴 등록 로드를 시작하지 못했습니다."));
}

void UWMenuHost::LoadWidget(uint64 Token, TSubclassOf<UWMenuWidget> Contract)
{
	const auto* Row = Registry->FindRow<FWUIScreenDefinition>(ActiveId, TEXT("Menu"), false);
	if (!Row || Row->Layer != EWUIScreenLayer::Menu || Row->WidgetClass.IsNull())
	{
		Fail(TEXT("메뉴 행·레이어·위젯 정의가 올바르지 않습니다."));
		return;
	}
	const auto Path = Row->WidgetClass.ToSoftObjectPath();
	const int32 Z = 50 + FMath::Clamp(Row->ZOrder, 0, 49);
	WidgetLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path,
		FStreamableDelegate::CreateWeakLambda(this, [this, Token, Contract, Path, Z]()
	{
		if (!IsCurrent(Token))
			return;
		UClass* Class = Cast<UClass>(Path.ResolveObject());
		if (!Class || !Class->IsChildOf(Contract) || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			Fail(TEXT("메뉴 표시 계약과 위젯 클래스가 일치하지 않습니다."));
			return;
		}
		Widget = CreateWidget<UWMenuWidget>(Controller.Get(), Class);
		if (!Widget || !Widget->AddToPlayerScreen(Z))
		{
			Fail(TEXT("메뉴를 로컬 화면에 연결하지 못했습니다."));
			return;
		}
		Widget->OnCloseRequested.AddUObject(this, &ThisClass::CloseMenu);
		PreviousFocus = FSlateApplication::Get().GetUserFocusedWidget(Controller->GetLocalPlayer()->GetControllerId());
		bPreviousCursor = Controller->bShowMouseCursor;
		// UIOnly로 공격/상호작용 키를 차단하고 이동/회전 잠금 카운터는 자신이 더한 횟수만 복원한다.
		Controller->SetIgnoreMoveInput(true);
		Controller->SetIgnoreLookInput(true);
		if (APawn* Pawn = Controller->GetPawn())
		{
			if (auto* Movement = Pawn->GetMovementComponent())
				Movement->StopMovementImmediately();
		}
		Controller->bShowMouseCursor = true;
		FInputModeUIOnly Input;
		Input.SetWidgetToFocus(Widget->TakeWidget());
		Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Controller->SetInputMode(Input);
		bOwnsInput = true;
		UE_LOG(LogTemp, Log, TEXT("UISystem Open menu=%s Class=%s"), *ActiveId.ToString(), *Class->GetName());
		OnOpened.Broadcast(ActiveId, Widget);
	}));
	if (!WidgetLoad)
		Fail(TEXT("메뉴 위젯 로드를 시작하지 못했습니다."));
}

void UWMenuHost::CloseMenu()
{
	const bool bWasOpen = IsOpenOrLoading();
	++Generation;
	ActiveId = NAME_None;
	if (RegistryLoad)
		RegistryLoad->CancelHandle();
	if (WidgetLoad)
		WidgetLoad->CancelHandle();
	RegistryLoad.Reset();
	WidgetLoad.Reset();
	if (bWasOpen)
		UWidgetBlueprintLibrary::CancelDragDrop();
	if (Widget)
	{
		Widget->OnCloseRequested.RemoveAll(this);
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	if (bOwnsInput && Controller.IsValid())
	{
		Controller->SetIgnoreMoveInput(false);
		Controller->SetIgnoreLookInput(false);
		Controller->bShowMouseCursor = bPreviousCursor;
		FInputModeGameOnly Input;
		Input.SetConsumeCaptureMouseDown(false);
		Controller->SetInputMode(Input);
		if (auto Focus = PreviousFocus.Pin())
			FSlateApplication::Get().SetUserFocus(Controller->GetLocalPlayer()->GetControllerId(), Focus);
	}
	bOwnsInput = false;
	PreviousFocus.Reset();
	Registry = nullptr;
	if (bWasOpen)
		OnClosed.Broadcast();
}

void UWMenuHost::Fail(const FString& Message)
{
	UE_LOG(LogTemp, Warning, TEXT("UISystem Menu=%s %s"), *ActiveId.ToString(), *Message);
	CloseMenu();
}

void UWMenuHost::Shutdown()
{
	CloseMenu();
	Controller.Reset();
}

void UWMenuHost::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
