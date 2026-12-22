// Copyright (C) 2026 TeamW. All Rights Reserved.
#if WITH_EDITOR
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Components/Button.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "ProjectW/UI/Mission/WMissionHUDWidget.h"
#include "ProjectW/UI/Theme/WHeartWidget.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "ProjectW/UI/Inventory/WInventoryUIBridge.h"

namespace
{
	// 명시적으로 요청한 실제 플레이 화면 기록용이다. 게임 상태를 바꾸거나 테스트를 시작하지 않는다.
	TWeakObjectPtr<UWorld> CaptureWorld;
	FTimerHandle CaptureTimer;
	FString CaptureDirectory;
	int32 FrameIndex = 0;
	int32 FrameLimit = 0;

	void CaptureFrame()
	{
		if (!CaptureWorld.IsValid())
		{
			return;
		}
		if (FrameIndex >= FrameLimit)
		{
			CaptureWorld->GetTimerManager().ClearTimer(CaptureTimer);
			UE_LOG(LogTemp, Log, TEXT("HeartHUD Capture complete frames=%d path=%s"), FrameIndex, *CaptureDirectory);
			return;
		}
		if (!FScreenshotRequest::IsScreenshotRequested())
		{
			const FString File = CaptureDirectory / FString::Printf(TEXT("frame-%04d.png"), FrameIndex++);
			FScreenshotRequest::RequestScreenshot(File, true, false);
		}
	}

	void BeginCapture(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->IsGameWorld())
		{
			return;
		}
		if (CaptureWorld.IsValid())
		{
			CaptureWorld->GetTimerManager().ClearTimer(CaptureTimer);
		}
		CaptureWorld = World;
		const float Seconds = Args.Num() > 0 ? FMath::Clamp(FCString::Atof(*Args[0]), 1.0f, 20.0f) : 12.0f;
		const int32 FPS = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 15) : 10;
		FrameIndex = 0;
		FrameLimit = FMath::CeilToInt(Seconds * FPS);
		CaptureDirectory = FPaths::ProjectSavedDir() / TEXT("HeartHUD") / FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S-%s"));
		IFileManager::Get().MakeDirectory(*CaptureDirectory, true);
		World->GetTimerManager().SetTimer(CaptureTimer, FTimerDelegate::CreateStatic(&CaptureFrame), 1.0f / FPS, true, 0.5f);
		UE_LOG(LogTemp, Log, TEXT("HeartHUD Capture started fps=%d path=%s"), FPS, *CaptureDirectory);
	}

	FAutoConsoleCommandWithWorldAndArgs RecordHeartHUD(
		TEXT("W.UI.RecordHeart"), TEXT("Record actual viewport PNG frames, including UMG: [seconds=12] [fps=10]. Editor builds only."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BeginCapture));

	UButton* FindHeartButton(UWorld* World)
	{
		for (TObjectIterator<UWMissionHUDWidget> It; It; ++It)
		{
			if (It->GetWorld() == World && It->IsInViewport())
			{
				if (auto* Heart = Cast<UWHeartWidget>(It->GetWidgetFromName(TEXT("Heart"))))
				{
					return Cast<UButton>(Heart->GetWidgetFromName(TEXT("HeartButton")));
				}
			}
		}
		return nullptr;
	}

	void DemonstrateHeart(UWorld* World)
	{
		if (!World || !World->IsGameWorld())
		{
			return;
		}
		// 전체화면 앱과 무관하게 실제 뷰포트를 기록한다. OS 입력이나 가짜 화면을 만들지 않는다.
		BeginCapture({TEXT("15"), TEXT("10")}, World);
		const TWeakObjectPtr<UWorld> Source = World;
		FTimerHandle Phase;
		World->GetTimerManager().SetTimer(Phase, FTimerDelegate::CreateLambda([Source]()
		{
			if (auto* Button = FindHeartButton(Source.Get()))
			{
				Button->OnHovered.Broadcast();
				UE_LOG(LogTemp, Log, TEXT("HeartHUD Demo UMG hover event"));
			}
		}), 3.0f, false);
		// 각 단계는 독립 타이머다. 기존 핸들을 재설정하여 앞 단계를 취소하지 않는다.
		Phase.Invalidate();
		World->GetTimerManager().SetTimer(Phase, FTimerDelegate::CreateLambda([Source]()
		{
			if (auto* Button = FindHeartButton(Source.Get()))
			{
				Button->OnUnhovered.Broadcast();
				Button->OnClicked.Broadcast();
				UE_LOG(LogTemp, Log, TEXT("HeartHUD Demo UMG click event"));
			}
		}), 6.0f, false);
		Phase.Invalidate();
		World->GetTimerManager().SetTimer(Phase, FTimerDelegate::CreateLambda([Source]()
		{
			if (Source.IsValid())
			{
				if (auto* Player = Source->GetFirstPlayerController())
				{
					if (auto* HUD = Player->GetHUD())
					{
						if (auto* Host = HUD->FindComponentByClass<UWMenuHost>())
						{
							Host->CloseMenu();
						}
						if (auto* Inventory = HUD->FindComponentByClass<UWInventoryUIBridge>())
						{
							Inventory->ToggleInventory();
							UE_LOG(LogTemp, Log, TEXT("HeartHUD Demo existing I route"));
						}
					}
				}
			}
		}), 9.0f, false);
		Phase.Invalidate();
		World->GetTimerManager().SetTimer(Phase, FTimerDelegate::CreateLambda([Source]()
		{
			if (Source.IsValid())
			{
				if (auto* Player = Source->GetFirstPlayerController())
				{
					if (auto* HUD = Player->GetHUD())
					{
						if (auto* Host = HUD->FindComponentByClass<UWMenuHost>())
						{
							Host->CloseMenu();
						}
					}
				}
			}
		}), 12.0f, false);
	}

	FAutoConsoleCommandWithWorld DemoHeartHUD(TEXT("W.UI.DemoHeart"),
		TEXT("Record actual UMG: idle, button hover, button click to K, I, close. Editor builds only."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DemonstrateHeart));
}
#endif
