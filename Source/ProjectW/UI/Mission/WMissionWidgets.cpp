// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionHUDWidget.h"
#include "WMissionResultWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/HorizontalBox.h"
#include "ProjectW/UI/Loadout/WBasicLoadoutWidget.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "ProjectW/UI/Theme/WHeartWidget.h"
#include "Materials/MaterialInstanceDynamic.h"

void UWMissionHUDWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    // 빈 영역은 게임 입력을 통과시키고 고정된 심장·보관함 버튼만 메뉴 요청을 보낸다.
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (Heart)
        Heart->OnClicked.AddWeakLambda(this, [this]() { OnLoadoutRequested.Broadcast(); });
    if (InventoryButton)
        InventoryButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RequestInventory);
}

void UWMissionHUDWidget::RequestInventory()
{
    OnInventoryRequested.Broadcast();
}

void UWMissionHUDWidget::PlayUpgradeResponse()
{
    if (Heart)
        Heart->PlayUpgradeResponse();
}

void UWMissionHUDWidget::ApplySnapshot(const FWMissionHUDView& Value)
{
    Snapshot = Value;
    if (VitalsImage)
        if (auto* Material = VitalsImage->GetDynamicMaterial())
            Material->SetScalarParameterValue(TEXT("Health"), Value.bHasHealth && Value.MaxHealth > 0 ? FMath::Clamp(Value.Health / Value.MaxHealth, 0.0f, 1.0f) : 0);
    if (HealthBar) HealthBar->SetPercent(Value.MaxHealth > 0 ? Value.Health / Value.MaxHealth : 0);
    if (HealthText) HealthText->SetText(Value.bHasHealth ? FText::Format(WUITheme::Text(TEXT("HUD.Health")), FText::AsNumber(FMath::RoundToInt(Value.Health)), FText::AsNumber(FMath::RoundToInt(Value.MaxHealth))) : FText::GetEmpty());
    if (ObjectiveText)
    {
        ObjectiveText->SetText(FText::Format(WUITheme::Text(TEXT("HUD.Objectives")), FText::AsNumber(Value.CompletedObjectives), FText::AsNumber(Value.RequiredObjectives)));
        ObjectiveText->SetVisibility(Value.bInStation ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }
    if (GuidanceText) GuidanceText->SetText(Value.Guidance);
    if (StationText)
    {
        StationText->SetText(Value.StationMission);
        StationText->SetVisibility(Value.bInStation ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (InteractionText) InteractionText->SetText(Value.Interaction);
    if (HotbarPanel && HotbarSlotClass)
    {
        if (HotbarPanel->GetChildrenCount() != Value.Actions.Num())
        {
            HotbarPanel->ClearChildren();
            for (const auto& Action : Value.Actions)
                if (auto* Child = CreateWidget<UWBasicSkillSlotWidget>(GetOwningPlayer(), HotbarSlotClass))
                    HotbarPanel->AddChildToHorizontalBox(Child);
        }
        for (int32 Index = 0; Index < Value.Actions.Num(); ++Index)
            if (auto* Child = Cast<UWBasicSkillSlotWidget>(HotbarPanel->GetChildAt(Index)))
            {
                const auto& Action = Value.Actions[Index];
                FWBasicSlotView Entry;
                Entry.RequestId = Action.Id;
                Entry.Name = Action.Name;
                Entry.Key = Action.Key;
                Entry.Tooltip = Action.Description;
                Entry.Icon = Action.Icon;
                Entry.EnhancementStage = Action.EnhancementStage;
                Entry.bEnabled = Action.bAvailable;
                Child->Apply(Entry);
                Child->ApplyCooldown(Action.Cooldown);
            }
    }
    // 정적 십자 배치는 Designer가 소유한다. 실제 장착·키·쿨다운의 사본만 이름으로 전달한다.
    for (const auto& Mapping : HUDSlotNames)
            if (auto* Child = Cast<UWBasicSkillSlotWidget>(GetWidgetFromName(Mapping.Value)))
            {
                FWBasicSlotView Entry;
                Entry.RequestId = Mapping.Key;
                Entry.bEnabled = false;
                const auto* Action = Value.Actions.FindByPredicate([&Mapping](const FWUIActionView& Item) { return Item.Id == Mapping.Key; });
                if (Action)
                {
                    Entry.Name = Action->Name;
                    Entry.Key = Action->Key;
                    Entry.Tooltip = Action->Description;
                    Entry.Icon = Action->Icon;
                    Entry.EnhancementStage = Action->EnhancementStage;
                    Entry.bEnabled = Action->bAvailable;
                }
                Child->Apply(Entry);
                Child->ApplyCooldown(Action ? Action->Cooldown : 0);
            }
    OnSnapshotChanged(Snapshot);
}

void UWMissionResultWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetIsFocusable(true);
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    if (ReturnButton) ReturnButton->OnClicked.AddDynamic(this, &ThisClass::RequestReturn);
}

void UWMissionResultWidget::ApplySnapshot(const FWMissionResultView& Value)
{
    Snapshot = Value;
    if (ResultText) ResultText->SetText(WUITheme::Text(Value.bSucceeded ? TEXT("Result.Success") : TEXT("Result.Failure")));
    if (DetailText) DetailText->SetText(FText::Format(WUITheme::Text(TEXT("Result.Details")), FText::AsNumber(Value.CompletedObjectives), FText::AsNumber(Value.RequiredObjectives), FText::AsNumber(Value.CurrencyReward), Value.Message, Value.ReturnStatus, Value.TravelError));
    if (ReturnButton) ReturnButton->SetIsEnabled(Value.bCanReturn);
    OnSnapshotChanged(Snapshot);
}

void UWMissionResultWidget::RequestReturn()
{
	// 표시 값은 수정하지 않는다. 최종 허용 조건은 요청을 받은 도메인이 다시 판정한다.
	if (Snapshot.bCanReturn)
		OnReturnRequested.Broadcast();
}
