// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionLoopHUD.h"
#include "WMissionUIBridge.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "InputMappingContext.h"
#include "Components/InputComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"

AWMissionLoopHUD::AWMissionLoopHUD()
{
	MissionUI = CreateDefaultSubobject<UWMissionUIBridge>(TEXT("MissionUI"));
}

void AWMissionLoopHUD::BeginPlay()
{
	Super::BeginPlay();
	MissionUI->Initialize(PlayerOwner);
	// Pawn 입력이 닫히거나 위젯 로드가 실패해도 복귀 요청은 남긴다.
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		EnableInput(PlayerOwner);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ThisClass::RequestReturn);
	}
}

void AWMissionLoopHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	MissionUI->Shutdown();
	Super::EndPlay(Reason);
}

void AWMissionLoopHUD::RequestReturn()
{
	MissionUI->RequestReturn();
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
		// 등록 누락·잘못된 클래스·로드 중에만 값 기반 임시 안내를 표시한다.
		const bool bResult = MissionUI->HasResult();
		if (bResult ? !MissionUI->HasResultScreen() : !MissionUI->HasHUDScreen())
		{
			DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.9f), 16, 16, Canvas->SizeX - 32, 290);
			Line(TEXT("[테스트용 임시 UI] UMG 등록/로드 대기 중"), FLinearColor::Yellow);
			Line(MissionUI->GetRegistrationError().ToString(), FLinearColor::Yellow);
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
					Line(TEXT("소방서로 복귀 / 이동 재시도 [R] (클릭)"));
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
		if (!bResult)
		{
			// 테스트용 임시 UI: 정식 환경/스킬 표시로 옮기지 않은 진단만 화면 아래에 유지한다.
			int32 Burning = 0, Ash = 0;
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (const auto* Fire = It->FindComponentByClass<UWFireStateComponent>())
				{
					Burning += !Fire->IsExtinguished();
					Ash += Fire->IsBurnedOut();
				}
			}
			Y = Canvas->SizeY - 90;
			Line(FString::Printf(TEXT("[테스트 환경] 연소 %d / 재 %d  |  물 Bolt: 오브젝트 명중 / 물 범위: 바닥도 진압"), Burning, Ash), FLinearColor(0, 1, 1));
			const APawn* Pawn = PlayerOwner->GetPawn();
			const auto* Skills = Pawn ? Pawn->FindComponentByClass<UWSkillComponent>() : nullptr;
			const UWAbility* Special = Skills ? Skills->GetEquippedAbility(EWAbilitySlot::SpecialAttack) : nullptr;
			const float Cooldown = Special ? Skills->GetCooldownRemaining(Special->GetAbilityId()) : 0;
			Line(FString::Printf(TEXT("[테스트 입력] 좌클릭 물 Bolt / 우클릭 물 범위: %s"), Cooldown > 0 ? *FString::Printf(TEXT("%.1f초"), Cooldown) : TEXT("준비")));
		}
		return;
	}

	// 소방서 화면은 후속 범위이므로 기존 정보와 상호작용 안내만 좁게 유지한다.
	const auto* Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.86f), 16, 16, Canvas->SizeX - 32, 250);
	Line(TEXT("[테스트용 임시 UI] 소방서 정보"), FLinearColor::Yellow);
	if (Station)
	{
		Line(TEXT("소방서  |  미션 패널 선택 → 출동 포탈"));
		Line(FString::Printf(TEXT("선택: %s"), *Station->GetSelectedMissionId().ToString()));
		if (Station->HasLastResult())
		{
			const FWMissionResult Result = Station->GetLastResult();
			Line(FString::Printf(TEXT("이전 출동: %s  |  %s  |  목표 %d / %d"), *Result.MissionId.ToString(), Result.bSucceeded ? TEXT("완료") : TEXT("실패"), Result.CompletedObjectives, Result.RequiredObjectives));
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
