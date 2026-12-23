// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Blueprint/UserWidget.h"
#include "WUITheme.generated.h"

/** 화면 이름과 무관한 공통 프레임 역할. 내용 아이콘과 게임 규칙을 포함하지 않는다. */
UENUM(BlueprintType)
enum class EWUIBrush : uint8
{
    Panel, FloatingPanel, InsetPanel, Tooltip,
    Slot, SlotHover, SlotPressed, SlotSelected, SlotDisabled,
    Socket, SocketFocus, Tab, TabActive, GaugeTrack, GaugeFill,
    Divider, TooltipTail, Ring, RingActive, Focus,
    Heart, Vitals,
    Button, ButtonHover, ButtonPressed, ButtonDisabled, ScreenDim,
    // 기존 에셋의 enum 값을 유지하도록 새 레이어 역할은 끝에 추가한다.
    SpellRoundBack, SpellRoundBase, SpellRoundTier1, SpellRoundTier2, SpellRoundHover,
    SpellHUDBack, SpellHUDBase, SpellHUDTier1, SpellHUDTier2, SpellHUDHover,
    RuneBack, RuneRim, RuneHover
};

UENUM(BlueprintType)
enum class EWUIInk : uint8 { Primary, Secondary, Muted, Accent, Danger, Health, Water };

/** 모든 Designer가 공유한다. 같은 리소스를 재임포트하거나 이 에셋의 브러시만 바꿔 스킨을 교체한다. */
UCLASS(BlueprintType)
class PROJECTW_API UWUITheme : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Theme")
    TMap<EWUIBrush, FSlateBrush> Brushes;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Theme")
    TMap<EWUIInk, FLinearColor> Inks;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Theme", meta=(AllowedClasses="/Script/Engine.Font"))
    TObjectPtr<UObject> Font;

    /** 표시 문구 에셋도 테마의 하드 참조로 유지해 배포 시 함께 수집한다. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Theme")
    TObjectPtr<class UStringTable> TextTable;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Theme")
    TSubclassOf<class UWUITooltip> TooltipClass;
};

/** 선택한 전역 테마는 UI 전용 설정이다. 도메인 상태나 화면 배치를 소유하지 않는다. */
UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWUIThemeSettings : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Theme")
    TSoftObjectPtr<UWUITheme> Theme;
};

/** 브러시의 역할만 Designer에 저장하므로 같은 테마를 쓰는 모든 화면에 교체가 반영된다. */
UCLASS(meta=(DisplayName="Theme Image"))
class PROJECTW_API UWThemeImage : public UImage
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    TObjectPtr<UWUITheme> Theme;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush ThemeRole = EWUIBrush::Panel;

    /** 원형 머티리얼의 선 두께를 유지하는 Designer 기준 지름이다. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    float ReferenceDiameter = 192;

    virtual void SynchronizeProperties() override;
    void SetThemeRole(EWUIBrush Role);

private:
    UPROPERTY(Transient)
    TObjectPtr<class UMaterialInstanceDynamic> RingMaterial;

    UPROPERTY(Transient)
    TObjectPtr<class UMaterialInterface> RingSource;
};

UCLASS(meta=(DisplayName="Theme Border"))
class PROJECTW_API UWThemeBorder : public UBorder
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    TObjectPtr<UWUITheme> Theme;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush ThemeRole = EWUIBrush::Panel;

    virtual void SynchronizeProperties() override;
    void SetThemeRole(EWUIBrush Role);
};

UCLASS(meta=(DisplayName="Theme Button"))
class PROJECTW_API UWThemeButton : public UButton
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    TObjectPtr<UWUITheme> Theme;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush NormalRole = EWUIBrush::Slot;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush HoverRole = EWUIBrush::SlotHover;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush PressedRole = EWUIBrush::SlotPressed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIBrush DisabledRole = EWUIBrush::SlotDisabled;

    virtual void SynchronizeProperties() override;
};

UCLASS(meta=(DisplayName="Theme Text"))
class PROJECTW_API UWThemeText : public UTextBlock
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    TObjectPtr<UWUITheme> Theme;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIInk Ink = EWUIInk::Primary;

    virtual void SynchronizeProperties() override;
};

UCLASS(meta=(DisplayName="Theme Progress Bar"))
class PROJECTW_API UWThemeProgressBar : public UProgressBar
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    TObjectPtr<UWUITheme> Theme;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Theme")
    EWUIInk Ink = EWUIInk::Health;

    virtual void SynchronizeProperties() override;
};

/** 표시할 문구만 받는 공통 툴팁. 크기·여백·폰트는 Designer가 소유한다. */
UCLASS(Blueprintable)
class PROJECTW_API UWUITooltip : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetContentText(const FText& Text);
protected:
    UPROPERTY(meta=(BindWidget))
    TObjectPtr<UTextBlock> ContentText;
};

namespace WUITheme
{
    PROJECTW_API const UWUITheme* Resolve(const UWUITheme* Override = nullptr);
    PROJECTW_API FText Text(const TCHAR* Key);
    PROJECTW_API FText KeyLabel(FKey Key);
    PROJECTW_API void SetTooltip(UUserWidget* Owner, const FText& Text);
}
