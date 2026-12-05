// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Blueprint/UserWidget.h"
#include "WUIScreenDefinition.generated.h"

UENUM(BlueprintType)
enum class EWUIScreenLayer : uint8
{
	HUD,
	Result,
	Menu
};

/** 행 이름이 안정적인 화면 ID다. 정의만 소유하며 체력·목표·결과를 저장하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWUIScreenDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWUIScreenLayer Layer = EWUIScreenLayer::HUD;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftClassPtr<UUserWidget> WidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="100"))
	int32 ZOrder = 0;
};

/** 로컬 화면 등록 위치만 설정한다. 실행 중 상태의 소유자는 아니다. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWUIScreenSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="UI")
	TSoftObjectPtr<UDataTable> ScreenTable;
};
