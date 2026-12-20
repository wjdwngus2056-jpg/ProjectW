// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WUITheme.h"
#include "Internationalization/StringTable.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

const UWUITheme* WUITheme::Resolve(const UWUITheme* Override)
{
    // 공통 설정을 우선하고 Designer의 에셋 참조는 최초 구성·쿠킹 참조로 보존한다.
    const auto* Shared = GetDefault<UWUIThemeSettings>()->Theme.LoadSynchronous();
    return Shared ? Shared : Override;
}

FText WUITheme::Text(const TCHAR* Key)
{
    // 고정 문장은 StringTable 에셋에서 관리하며 코드에는 안정 키만 둔다.
    const auto* Skin = Resolve();
    return Skin && Skin->TextTable ? FText::FromStringTable(Skin->TextTable->GetStringTableId(), Key) : FText::GetEmpty();
}

FText WUITheme::KeyLabel(FKey Key)
{
    if (Key == EKeys::LeftMouseButton) return Text(TEXT("Key.LMB"));
    if (Key == EKeys::RightMouseButton) return Text(TEXT("Key.RMB"));
    return Key.GetDisplayName();
}

void UWThemeImage::SynchronizeProperties()
{
    if (const auto* Skin = WUITheme::Resolve(Theme))
        if (const auto* Value = Skin->Brushes.Find(ThemeRole))
        {
            SetBrush(*Value);
            if (auto* Material = Cast<UMaterialInterface>(Value->GetResourceObject());
                Material && (ThemeRole == EWUIBrush::Ring || ThemeRole == EWUIBrush::RingActive))
            {
                if (!RingMaterial || RingSource != Material)
                {
                    RingMaterial = UMaterialInstanceDynamic::Create(Material, this);
                    RingSource = Material;
                }
                RingMaterial->SetScalarParameterValue(TEXT("Diameter"), FMath::Max(1.0f, ReferenceDiameter));
                SetBrushResourceObject(RingMaterial);
            }
        }
    Super::SynchronizeProperties();
}

void UWThemeImage::SetThemeRole(EWUIBrush Role)
{
    ThemeRole = Role;
    SynchronizeProperties();
}

void UWThemeBorder::SynchronizeProperties()
{
    if (const auto* Skin = WUITheme::Resolve(Theme))
        if (const auto* Value = Skin->Brushes.Find(ThemeRole))
            SetBrush(*Value);
    Super::SynchronizeProperties();
}

void UWThemeBorder::SetThemeRole(EWUIBrush Role)
{
    ThemeRole = Role;
    SynchronizeProperties();
}

void UWThemeButton::SynchronizeProperties()
{
    if (const auto* Skin = WUITheme::Resolve(Theme))
    {
        FButtonStyle Style = GetStyle();
        if (const auto* Value = Skin->Brushes.Find(NormalRole)) Style.SetNormal(*Value);
        if (const auto* Value = Skin->Brushes.Find(HoverRole)) Style.SetHovered(*Value);
        if (const auto* Value = Skin->Brushes.Find(PressedRole)) Style.SetPressed(*Value);
        if (const auto* Value = Skin->Brushes.Find(DisabledRole)) Style.SetDisabled(*Value);
        SetStyle(Style);
    }
    Super::SynchronizeProperties();
}

void UWThemeText::SynchronizeProperties()
{
    if (const auto* Skin = WUITheme::Resolve(Theme))
    {
        if (const auto* Value = Skin->Inks.Find(Ink)) SetColorAndOpacity(FSlateColor(*Value));
        FSlateFontInfo Style = GetFont();
        if (Skin->Font) Style.FontObject = Skin->Font;
        SetFont(Style);
    }
    Super::SynchronizeProperties();
}

void UWThemeProgressBar::SynchronizeProperties()
{
    if (const auto* Skin = WUITheme::Resolve(Theme))
    {
        FProgressBarStyle Style = GetWidgetStyle();
        if (const auto* Value = Skin->Brushes.Find(EWUIBrush::GaugeTrack)) Style.SetBackgroundImage(*Value);
        if (const auto* Value = Skin->Brushes.Find(EWUIBrush::GaugeFill)) Style.SetFillImage(*Value);
        SetWidgetStyle(Style);
        if (const auto* Value = Skin->Inks.Find(Ink)) SetFillColorAndOpacity(*Value);
    }
    Super::SynchronizeProperties();
}

void UWUITooltip::SetContentText(const FText& Text)
{
    if (ContentText) ContentText->SetText(Text);
}

void WUITheme::SetTooltip(UUserWidget* Owner, const FText& Text)
{
    if (!Owner) return;
    // 항목을 갱신할 때도 같은 툴팁 인스턴스를 재사용한다. 빈 슬롯은 이전 설명을 지운다.
    if (Text.IsEmpty()) { Owner->SetToolTip(nullptr); return; }
    auto* Tip = Cast<UWUITooltip>(Owner->GetToolTip());
    if (!Tip)
    {
        const auto* Skin = Resolve();
        if (!Skin || !Skin->TooltipClass) return;
        Tip = CreateWidget<UWUITooltip>(Owner->GetOwningPlayer(), Skin->TooltipClass);
        Owner->SetToolTip(Tip);
    }
    if (Tip) Tip->SetContentText(Text);
}
