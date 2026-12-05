// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WMenuHost.generated.h"

class UWMenuWidget;
class UDataTable;
class SWidget;
struct FStreamableHandle;

DECLARE_MULTICAST_DELEGATE_TwoParams(FWMenuOpened, FName, UWMenuWidget*);
DECLARE_MULTICAST_DELEGATE(FWMenuClosed);

/** 로컬 HUD 수명의 메뉴 생성/닫기 경계. 기존 화면 테이블을 공유하며 도메인을 알지 않는다. */
UCLASS()
class PROJECTW_API UWMenuHost : public UActorComponent
{
	GENERATED_BODY()

public:
	UWMenuHost();
	void Initialize(APlayerController* OwnerController);
	void Shutdown();
	void OpenMenu(FName ScreenId, TSubclassOf<UWMenuWidget> Contract);
	void CloseMenu();
	bool IsOpenOrLoading() const { return !ActiveId.IsNone(); }
	FWMenuOpened OnOpened;
	FWMenuClosed OnClosed;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void LoadWidget(uint64 Token, TSubclassOf<UWMenuWidget> Contract);
	bool IsCurrent(uint64 Token) const;
	void Fail(const FString& Message);

	TWeakObjectPtr<APlayerController> Controller;
	TWeakPtr<SWidget> PreviousFocus;
	TSharedPtr<FStreamableHandle> RegistryLoad;
	TSharedPtr<FStreamableHandle> WidgetLoad;
	FName ActiveId;
	uint64 Generation = 0;
	bool bOwnsInput = false;
	bool bPreviousCursor = false;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Registry;

	UPROPERTY(Transient)
	TObjectPtr<UWMenuWidget> Widget;
};
