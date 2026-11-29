// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionLoopHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "InputMappingContext.h"
#include "Components/InputComponent.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WFireSuppressionComponent.h"
#include "ProjectW/Actors/WorldObjects/WFireSource.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"

void AWMissionLoopHUD::BeginPlay()
{
	Super::BeginPlay();
	// 캐릭터와 입력 수명을 분리하여 초기화 실패 결과에서도 복귀를 요청할 수 있게 한다.
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		EnableInput(PlayerOwner);
		InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ThisClass::RequestReturn);
	}
}

void AWMissionLoopHUD::RequestReturn()
{
	// 실패 복귀/이동 오류 재요청만 전달한다. 성공의 귀환 연출은 우회할 수 없다.
	if (AWMissionGameMode* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>()) Mode->TryReturnToStation(PlayerOwner);
}

void AWMissionLoopHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	if (BoxName == TEXT("ReturnToStation")) RequestReturn();
}

void AWMissionLoopHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !PlayerOwner) return;
	// 화면 교체 뒤에도 같은 GameState 조회와 GameMode 요청 계약을 사용한다.
	const AWMissionGameState* State = GetWorld()->GetGameState<AWMissionGameState>();
	const AWFireStationGameMode* Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	float Y = 26.0f;
	auto Line = [this, &Y](const FString& Text, FLinearColor Color = FLinearColor::White)
	{
		DrawText(Text, Color, 30.0f, Y, GEngine->GetMediumFont(), 1.1f);
		Y += 30.0f;
	};
	// 임시 UI 표시를 별도 첫 줄로 두고, 안내·버튼·클릭 영역을 같은 행 간격만큼 함께 내린다.
	DrawRect(FLinearColor(0.01f, 0.02f, 0.03f, 0.86f), 16.0f, 16.0f, Canvas->SizeX - 32.0f, State ? 370.0f : 270.0f);
	Line(TEXT("[테스트용 임시 UI] 구조 → 전투 → 진압 → 지정 탈출 확인"), FLinearColor::Yellow);
	// 전투 담당 컴포넌트 조회만 사용한다. 임시 표시를 정식 HUD로 교체해도 판정은 유지된다.
	if (const APawn* Pawn = PlayerOwner->GetPawn())
	{
		const auto* Health = Pawn->FindComponentByClass<UWHealthComponent>();
		const auto* Skills = Pawn->FindComponentByClass<UWSkillComponent>();
		const UWAbility* Special = Skills ? Skills->GetEquippedAbility(EWAbilitySlot::SpecialAttack) : nullptr;
		const float Cooldown = Special ? Skills->GetCooldownRemaining(Special->GetAbilityId()) : 0;
		if (Health) Line(FString::Printf(TEXT("체력 %.0f / %.0f  |  좌클릭 Bolt  |  우클릭 범위 공격: %s"), Health->GetHealth(), Health->MaxHealth,
			Cooldown > 0 ? *FString::Printf(TEXT("%.1f초"), Cooldown) : TEXT("준비")), Health->IsDead() ? FLinearColor::Red : FLinearColor::White);
	}
	if (State && State->HasResult())
	{
		const FWMissionResult Result = State->GetResult();
		Line(Result.bSucceeded ? TEXT("미션 완료") : TEXT("미션 실패"), Result.bSucceeded ? FLinearColor::Green : FLinearColor::Yellow);
		Line(FString::Printf(TEXT("%s  |  목표 %d / %d"), *Result.MissionId.ToString(), Result.CompletedObjectives, Result.RequiredObjectives));
		Line(Result.Message.ToString());
		Line(State->GetTravelError().ToString(), FLinearColor::Yellow);
		if (State->GetPhase() == EWMissionPhase::Returning)
		{
			Line(TEXT("소방서로 복귀 중..."));
		}
		else if (State->GetPhase() == EWMissionPhase::ReturnSequence)
		{
			Line(TEXT("탈출 수락 완료. 귀환 연출 종료 후 소방서로 이동합니다."));
		}
		else if (const auto* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>(); Mode && Mode->CanReturnToStation())
		{
			const FVector2D Position(30.0f, Y + 12.0f);
			DrawRect(FLinearColor(0.08f, 0.28f, 0.4f, 1.0f), Position.X, Position.Y, 380.0f, 48.0f);
			DrawText(TEXT("[테스트 R] 소방서 복귀 / 이동 재시도 (클릭)"), FLinearColor::White, Position.X + 12, Position.Y + 12, GEngine->GetMediumFont());
			// 새 표시 줄을 반영한 버튼 좌표를 그대로 사용해 보이는 영역과 클릭 영역을 맞춘다.
			AddHitBox(Position, FVector2D(380, 48), TEXT("ReturnToStation"), true);
		}
		return;
	}
	if (State)
	{
		Line(FString::Printf(TEXT("필수 목표: %d / %d  |  %s"), State->GetCompletedObjectives(), State->GetRequiredObjectives(), *State->GetMissionId().ToString()));
		Line(FString::Printf(TEXT("현재 시도: %s"), *State->GetAttemptId().ToString(EGuidFormats::Short)));
		if (State->GetPhase() == EWMissionPhase::EntrySequence)
		{
			Line(TEXT("미션 진입 연출 중. 종료 후 플레이를 시작합니다."));
			return;
		}

		if (const APawn* Pawn = PlayerOwner->GetPawn())
		{
			if (const auto* Tool = Pawn->FindComponentByClass<UWFireSuppressionComponent>())
			{
				const AWFireSource* Fire = Tool->GetCurrentTarget();
				Line(Fire ? FString::Printf(TEXT("[테스트 도구] 진압 중: 남은 강도 %.1f"), Fire->GetIntensity()) :
					TEXT("[테스트 도구] 화재 조준 + E 유지 / 사거리 650cm / 벽 뒤 차단"), FLinearColor(0, 1, 1));
				// 선은 판정 결과를 표현할 뿐이다. 정식 호스/마법 이펙트는 이 조회 계약을 재사용한다.
				if (Tool->IsUseRequested())
					DrawDebugLine(GetWorld(), Tool->GetTraceStart(), Tool->GetTraceEnd(), Fire ? FColor::Cyan : FColor::Silver, false, -1, 0, 5);
			}
		}

		if (State->IsExtractionAvailable())
		{
			Line(TEXT("모든 필수 목표 완료. 시작 지점 옆 [TEST] EXIT로 돌아가 상호작용하세요."), FLinearColor::Green);
			Line(TEXT("[테스트 탈출 표시] 지점에서 탈출해야 성공합니다. T 결과 확정은 비활성화했습니다."));
		}
		else if (!State->IsObjectiveCompleted(TEXT("RescueCitizen"))) Line(TEXT("앞쪽 SOS 시민을 구조하면 지정 적 전투가 열립니다."));
		else if (State->IsObjectiveCompleted(TEXT("DefeatThreat01")) && State->IsObjectiveCompleted(TEXT("DefeatThreat02")) && State->IsObjectiveCompleted(TEXT("DefeatThreat03")))
		{
			Line(TEXT("지정 적 처치 완료. 안쪽 [TEST] FIRE 3개를 E 유지로 진압하세요."), FLinearColor::Yellow);
			Line(TEXT("중단해도 진압량은 유지됩니다. 공격하면 도구를 중단하며 E를 다시 눌러 재개합니다."));
		}
		else
		{
			Line(TEXT("지정 적을 처치하세요. 주황 예고를 피해 이동하세요."), FLinearColor::Yellow);
			Line(TEXT("우클릭: 커서 주변 작은 범위 / 최대 거리 850cm. [TEST] FOLLOW는 따라가기 검증용 NPC."));
		}
	}
	else if (Station)
	{
		Line(TEXT("소방서  |  미션 패널 선택 → 출동 포탈"));
		Line(FString::Printf(TEXT("선택: %s"), *Station->GetSelectedMissionId().ToString()));
		if (Station->HasLastResult())
		{
			const FWMissionResult Result = Station->GetLastResult();
			Line(FString::Printf(TEXT("이전 출동: %s  |  %s  |  목표 %d / %d"), *Result.MissionId.ToString(), Result.bSucceeded ? TEXT("완료") : TEXT("실패"), Result.CompletedObjectives, Result.RequiredObjectives));
		}
		if (!Station->GetTravelError().IsEmpty()) Line(Station->GetTravelError().ToString(), FLinearColor::Yellow);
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
					if (Mapping.Action == Controller->InteractionAction) { KeyText = Mapping.Key.GetDisplayName().ToString(); break; }
				}
			}
			Line(FString::Printf(TEXT("[%s] %s"), *KeyText, *Cast<IWInteractable>(Target)->GetInteractionText(const_cast<AWPlayerCharacter*>(Character)).ToString()), FLinearColor::Green);
		}
	}
}
