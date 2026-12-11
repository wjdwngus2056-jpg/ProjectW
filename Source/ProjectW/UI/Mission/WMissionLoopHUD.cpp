// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionLoopHUD.h"
#include "ProjectW/UI/Training/WTrainingUIBridge.h"
#include "WMissionUIBridge.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "ProjectW/UI/Inventory/WInventoryUIBridge.h"
#include "ProjectW/UI/Loadout/WBasicLoadoutUIBridge.h"
#include "ProjectW/UI/Rewards/WRuneRewardUIBridge.h"
#include "ProjectW/UI/Rewards/WSpellVariantUIBridge.h"
#include "Engine/Canvas.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"
#include "Engine/Engine.h"
#include "InputMappingContext.h"
#include "Components/InputComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"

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
	BasicLoadoutUI->ToggleLoadout();
}

void AWMissionLoopHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	if (BoxName == TEXT("ReturnToStation"))
		RequestReturn();
}

void AWMissionLoopHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !PlayerOwner)
		return;

	float Y = 26;
	auto Line = [this, &Y](const FString& Text, FLinearColor Color = FLinearColor::White)
	{
		DrawText(Text, Color, 30, Y, GEngine->GetMediumFont(), 1.0f);
		Y += 28;
	};
	if (MissionUI->IsMissionActive())
	{
		// 화면을 로드하지 못해도 플레이에 필요한 상태와 복귀 경로는 제공한다.
		const bool bResult = MissionUI->HasResult();
		if (bResult ? !MissionUI->HasResultScreen() : !MissionUI->HasHUDScreen())
		{
			DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.9f), 16, 16, Canvas->SizeX - 32, 290);
			if (bResult)
			{
				const FWMissionResultView& Value = MissionUI->GetResultView();
				Line(Value.bSucceeded ? TEXT("미션 완료") : TEXT("미션 실패"));
				Line(Value.Message.ToString());
				Line(Value.ReturnStatus.ToString());
				Line(Value.TravelError.ToString());
				if (Value.bCanReturn)
				{
					DrawRect(FLinearColor(0.08f, 0.28f, 0.4f), 30, Y, 400, 42);
					Line(TEXT("소방군 거점로 복귀 / 이동 재시도 [F] (클릭)"));
					AddHitBox(FVector2D(30, Y - 28), FVector2D(400, 42), TEXT("ReturnToStation"), true);
				}
			}
			else
			{
				const FWMissionHUDView& Value = MissionUI->GetHUDView();
				Line(FString::Printf(TEXT("체력 %.0f / %.0f  |  필수 목표 %d / %d"), Value.Health, Value.MaxHealth, Value.CompletedObjectives, Value.RequiredObjectives));
				Line(Value.Guidance.ToString());
				Line(Value.Interaction.ToString(), FLinearColor::Green);
			}
		}
		return;
	}

	// 소방군 거점 화면은 후속 범위이므로 기존 정보와 상호작용 안내만 좁게 유지한다.
	const auto* Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.86f), 16, 16, Canvas->SizeX - 32, 250);
	if (Station)
	{
		Line(WEnhancementPresentation::Text(TEXT("Loadout.HudStation")).ToString());
		Line(FString::Printf(TEXT("선택: %s"), *Station->GetSelectedMissionDisplayName().ToString()));
		if (Station->HasLastResult())
		{
			const FWMissionResult Result = Station->GetLastResult();
			Line(FString::Printf(TEXT("이전 출동: %s  |  %s  |  목표 %d / %d"), *Result.MissionId.ToString(), Result.bSucceeded ? TEXT("완료") : TEXT("실패"), Result.CompletedObjectives, Result.RequiredObjectives));
			Line(FText::Format(WEnhancementPresentation::Text(TEXT("Loadout.HudReward")), FText::AsNumber(Result.CurrencyReward)).ToString());
		}
		if (!Station->GetTravelError().IsEmpty())
			Line(Station->GetTravelError().ToString(), FLinearColor::Yellow);
	}
	if (const AWPlayerCharacter* Character = Cast<AWPlayerCharacter>(PlayerOwner->GetPawn()))
	{
		if (AActor* Target = Character->FindInteractionTarget())
		{
			FString KeyText = TEXT("상호작용");
			if (const AWPlayerController* Controller = Cast<AWPlayerController>(PlayerOwner); Controller && Controller->MainMappingContext)
			{
				for (const FEnhancedActionKeyMapping& Mapping : Controller->MainMappingContext->GetMappings())
				{
					if (Mapping.Action == Controller->InteractionAction)
					{
						KeyText = Mapping.Key.GetDisplayName().ToString();
						break;
					}
				}
			}
			Line(FString::Printf(TEXT("[%s] %s"), *KeyText, *Cast<IWInteractable>(Target)->GetInteractionText(const_cast<AWPlayerCharacter*>(Character)).ToString()), FLinearColor::Green);
		}
	}
}
