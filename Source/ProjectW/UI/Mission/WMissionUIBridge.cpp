// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionUIBridge.h"
#include "ProjectW/UI/Theme/WUITheme.h"
#include "ProjectW/UI/Loadout/WSpellPresentation.h"
#include "ProjectW/UI/Inventory/WEnhancementPresentation.h"

#include "WMissionHUDWidget.h"
#include "WMissionBoardWidget.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/AbilitySystem/Input/WHotbarInputComponent.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "WMissionResultWidget.h"
#include "ProjectW/UI/Screens/WMenuHost.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "TimerManager.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Actors/Player/WPlayerCharacter.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "ProjectW/UI/Screens/WUIScreenDefinition.h"

namespace
{
	const FName MissionBoardScreenId(TEXT("Station.MissionBoard"));
}

UWMissionUIBridge::UWMissionUIBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWMissionUIBridge::Initialize(APlayerController* OwnerController, UWMenuHost* Host)
{
	Shutdown();
	if (!IsValid(OwnerController) || !OwnerController->IsLocalController() || OwnerController->GetWorld() != GetWorld())
		return;

	bActive = true;
	Controller = OwnerController;
	MenuHost = Host;
	StationMode = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	if (StationMode.IsValid() && Host)
	{
		StationMode->OnMissionBoardRequested.AddUObject(this, &ThisClass::OpenMissionBoard);
		Host->OnOpened.AddUObject(this, &ThisClass::HandleMenuOpened);
		Host->OnClosed.AddUObject(this, &ThisClass::HandleMenuClosed);
	}

	OwnerController->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::HandlePawnChanged);
	GameStateHandle = GetWorld()->GameStateSetEvent.AddUObject(this, &ThisClass::HandleGameStateSet);
	HandlePawnChanged(nullptr, OwnerController->GetPawn());
	HandleGameStateSet(GetWorld()->GetGameState());
	LoadRegistry();
	// 현재 탐색 API는 이동/거리 기반이다. 안내만 저빈도로 탐색하고 문구 변화 때만 위젯에 알린다.
	GetWorld()->GetTimerManager().SetTimer(InteractionTimer, this, &ThisClass::RefreshInteraction, 0.1f, true);
}

void UWMissionUIBridge::OpenMissionBoard(APlayerController* Requester)
{
	if (bActive && Controller.Get() == Requester && MenuHost.IsValid())
	{
		MenuHost->OpenMenu(MissionBoardScreenId, UWMissionBoardWidget::StaticClass());
	}
}

void UWMissionUIBridge::HandleMenuOpened(FName Id, UWMenuWidget* Widget)
{
	if (Id != MissionBoardScreenId || !StationMode.IsValid())
	{
		return;
	}

	MissionBoard = CastChecked<UWMissionBoardWidget>(Widget);
	MissionBoard->OnMissionChosen.AddUObject(this, &ThisClass::SelectBoardMission);
	MissionBoard->ApplyOffers(StationMode->GetMissionOffers(), StationMode->GetSelectedMissionId());
}

void UWMissionUIBridge::HandleMenuClosed()
{
	if (MissionBoard.IsValid())
	{
		MissionBoard->OnMissionChosen.RemoveAll(this);
	}
	MissionBoard.Reset();
}

void UWMissionUIBridge::SelectBoardMission(FName MissionId)
{
	if (!MissionBoard.IsValid() || !StationMode.IsValid() || !MenuHost.IsValid())
	{
		return;
	}

	// 목록이 열린 뒤 상태가 바뀐 요청도 기존 규칙으로 재검증한다.
	if (StationMode->CanOpenMissionBoard(Controller.Get()) && StationMode->SelectMission(MissionId))
	{
		MenuHost->CloseMenu();
	}
	else
	{
		MissionBoard->ShowSelectionRejected();
	}
}

void UWMissionUIBridge::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	// Pawn 교체와 종료에서 이전 플레이어의 강화 반응 구독을 남기지 않는다.
	if (SkillSource.IsValid())
	{
		SkillSource->OnMissionSpellEnhanced.RemoveAll(this);
		SkillSource->OnLoadoutChanged.RemoveAll(this);
	}
	SkillSource = NewPawn ? NewPawn->FindComponentByClass<UWSkillComponent>() : nullptr;
	if (bActive && SkillSource.IsValid())
	{
		const TWeakObjectPtr<UWSkillComponent> Source = SkillSource;
		SkillSource->OnMissionSpellEnhanced.AddWeakLambda(this, [this, Source](FName SlotId)
		{
			if (bActive && SkillSource == Source)
			{
				RefreshInteraction();
				if (HUDWidget)
					HUDWidget->PlayUpgradeResponse();
			}
		});
		SkillSource->OnLoadoutChanged.AddWeakLambda(this, [this, Source]()
		{
			if (bActive && SkillSource == Source)
				RefreshInteraction();
		});
	}
	if (UWHealthComponent* Previous = HealthSource.Get())
		Previous->OnHealthChanged.Remove(HealthHandle);
	HealthSource.Reset();
	++HUDView.HealthSourceRevision;
	HUDView.bHasHealth = false;
	HUDView.Health = 0;
	HUDView.MaxHealth = 0;
	HUDView.Interaction = FText::GetEmpty();
	if (bActive && IsValid(NewPawn) && NewPawn->GetWorld() == GetWorld())
	{
		HealthSource = NewPawn->FindComponentByClass<UWHealthComponent>();
		if (UWHealthComponent* Health = HealthSource.Get())
		{
			const TWeakObjectPtr<UWHealthComponent> Source = Health;
			HealthHandle = Health->OnHealthChanged.AddWeakLambda(this, [this, Source](float Current, float Maximum)
			{
				// 이전 Pawn에서 이미 큐에 들어간 알림도 현재 화면에는 적용하지 않는다.
				if (bActive && Source.IsValid() && HealthSource == Source)
					UpdateHealth(Current, Maximum);
			});
			HUDView.bHasHealth = true;
			HUDView.Health = Health->GetHealth();
			HUDView.MaxHealth = Health->MaxHealth;
		}
	}
	// 새 소유자는 기존 화면에도 즉시 초기 스냅샷을 제공한다.
	RefreshViews();
	if (HUDWidget)
		HUDWidget->ApplySnapshot(HUDView);
}

void UWMissionUIBridge::UpdateHealth(float Current, float Maximum)
{
	if (HUDView.bHasHealth && HUDView.Health == Current && HUDView.MaxHealth == Maximum)
		return;

	HUDView.bHasHealth = true;
	HUDView.Health = Current;
	HUDView.MaxHealth = Maximum;
	if (HUDWidget)
		HUDWidget->ApplySnapshot(HUDView);
}

void UWMissionUIBridge::HandleGameStateSet(AGameStateBase* NewState)
{
	auto* Next = Cast<AWMissionGameState>(NewState);
	if (!bActive || MissionState.Get() == Next)
		return;

	if (AWMissionGameState* Previous = MissionState.Get())
		Previous->OnMissionStateChanged.Remove(MissionHandle);
	if (MenuHost.IsValid())
		MenuHost->CloseMenu();
	CloseScreen(false);
	CloseScreen(true);
	MissionState = Next;
	MissionStatus = FWMissionStatus();
	if (Next && Next->GetWorld() == GetWorld())
	{
		const TWeakObjectPtr<AWMissionGameState> Source = Next;
		MissionHandle = Next->OnMissionStateChanged.AddWeakLambda(this, [this, Source](const FWMissionStatus& Value)
		{
			if (bActive && Source.IsValid() && MissionState == Source)
				HandleMissionChanged(Value);
		});
		// 구독 후 원본을 읽어 초기 알림보다 늦게 생성된 화면도 현재 시도로 시작한다.
		HandleMissionChanged(Next->GetStatusSnapshot());
		LoadRegistry();
	}
	else
	{
		MissionState.Reset();
		RefreshViews();
	}
}

void UWMissionUIBridge::HandleMissionChanged(const FWMissionStatus& Value)
{
	MissionStatus = Value;
	// 결과 포커스를 잡기 전에 메뉴·드래그·자신이 추가한 입력 잠금을 먼저 정리한다.
	if ((Value.bHasResult || (Value.Phase != EWMissionPhase::InProgress && Value.Phase != EWMissionPhase::ExtractionAvailable)) && MenuHost.IsValid())
		MenuHost->CloseMenu();
	RefreshViews();
	RefreshScreens();
}

void UWMissionUIBridge::RefreshViews()
{
	FWMissionHUDView Next = HUDView;
	Next.MissionId = MissionStatus.MissionId;
	Next.CompletedObjectives = MissionStatus.CompletedObjectives;
	Next.RequiredObjectives = MissionStatus.RequiredObjectives;
	Next.bExtractionAvailable = MissionStatus.Phase == EWMissionPhase::ExtractionAvailable;
    Next.bInStation = StationMode.IsValid() && !IsMissionActive();
    Next.StationMission = Next.bInStation ? StationMode->GetSelectedMissionDisplayName() : FText::GetEmpty();
    if (Next.bInStation)
        Next.Guidance = StationMode->GetTravelError();
    else if (!MissionStatus.TravelError.IsEmpty())
        Next.Guidance = MissionStatus.TravelError;
    else if (MissionStatus.Phase == EWMissionPhase::EntrySequence)
        Next.Guidance = WUITheme::Text(TEXT("HUD.Entry"));
    else if (Next.bExtractionAvailable)
        Next.Guidance = WUITheme::Text(TEXT("HUD.Extract"));
    else if (MissionStatus.Phase == EWMissionPhase::Preparing)
        Next.Guidance = WUITheme::Text(TEXT("HUD.Preparing"));
    else
        Next.Guidance = FText::GetEmpty();
    if (MissionStatus.bHasResult)
        Next.Interaction = FText::GetEmpty();
    HUDView = Next;
    if (HUDWidget) HUDWidget->ApplySnapshot(HUDView);

	FWMissionResultView Result;
	Result.MissionId = MissionStatus.Result.MissionId;
	Result.bSucceeded = MissionStatus.Result.bSucceeded;
	Result.CompletedObjectives = MissionStatus.Result.CompletedObjectives;
	Result.RequiredObjectives = MissionStatus.Result.RequiredObjectives;
	Result.Message = MissionStatus.Result.Message;
	Result.CurrencyReward = MissionStatus.Result.CurrencyReward;
	Result.TravelError = MissionStatus.TravelError;
	const auto* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>();
	Result.bCanReturn = Mode && Mode->CanReturnToStation();
	if (MissionStatus.Phase == EWMissionPhase::Returning)
		Result.ReturnStatus = WUITheme::Text(TEXT("Result.Returning"));
	else if (MissionStatus.bHasResult && MissionStatus.Result.bSucceeded && !Result.bCanReturn)
		Result.ReturnStatus = WUITheme::Text(TEXT("Result.AutoReturn"));
	else if (Result.bCanReturn)
		Result.ReturnStatus = FText::GetEmpty();

	const bool bResultChanged = Result.MissionId != ResultView.MissionId || Result.bSucceeded != ResultView.bSucceeded ||
		Result.CurrencyReward != ResultView.CurrencyReward ||
		Result.CompletedObjectives != ResultView.CompletedObjectives || Result.RequiredObjectives != ResultView.RequiredObjectives ||
		Result.bCanReturn != ResultView.bCanReturn || !Result.Message.EqualTo(ResultView.Message) ||
		!Result.ReturnStatus.EqualTo(ResultView.ReturnStatus) || !Result.TravelError.EqualTo(ResultView.TravelError);
	ResultView = Result;
	if (bResultChanged && ResultWidget)
		ResultWidget->ApplySnapshot(ResultView);
}

void UWMissionUIBridge::RefreshInteraction()
{
    // 기존 0.1초 표시 주기에서 단축바·쿨다운·상호작용의 값 사본만 갱신한다.
    const APawn* Pawn = Controller.IsValid() ? Controller->GetPawn().Get() : nullptr;
    const auto* Player = Controller.IsValid() ? Controller->GetLocalPlayer() : nullptr;
    const auto* Profile = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
    const auto* Input = Pawn ? Pawn->FindComponentByClass<UWHotbarInputComponent>() : nullptr;
    const auto* Skills = Pawn ? Pawn->FindComponentByClass<UWSkillComponent>() : nullptr;
    HUDView.Actions.Empty();
    if (Profile && Profile->IsReady() && Input && Skills)
    {
        const auto Benefits = Profile->GetBenefits();
        for (FName Id : Profile->GetLoadoutRules().OrderedHotbar())
        {
            const FName NodeId = Profile->GetState().HotbarNodes.FindRef(Id);
            const auto* Basic = Profile->GetLoadoutRules().GetBasicSkills().Find(NodeId);
            if (!Basic) continue;
            const auto* Class = Benefits.AbilitiesByNode.Find(NodeId);
            const auto* Ability = Class ? Skills->FindAbility(Class->GetDefaultObject()->GetAbilityId()) : nullptr;
            FWUIActionView Action;
            Action.Id = Id;
            Action.Name = Basic->DisplayName;
            Action.Key = WUITheme::KeyLabel(Input->GetKey(Id));
            Action.Icon = Basic->Icon;
            Action.EnhancementStage = WSpellPresentation::Stage(*Basic, Skills);
            Action.Description = Basic->Description;
            Action.bAvailable = Ability != nullptr;
            Action.Cooldown = Ability ? Skills->GetCooldownRemaining(Ability->GetAbilityId()) : 0;
            Action.CooldownDuration = Ability ? Skills->GetCooldownDuration(Ability->GetAbilityId()) : 0;
            HUDView.Actions.Add(Action);
        }
    }
    FText Interaction;
    if (StationMode.IsValid() || (IsMissionActive() && !HasResult() &&
        (MissionStatus.Phase == EWMissionPhase::InProgress || HUDView.bExtractionAvailable)))
    {
        auto* Character = Controller.IsValid() ? Cast<AWPlayerCharacter>(Controller->GetPawn()) : nullptr;
        AActor* Target = Character ? Character->FindInteractionTarget() : nullptr;
        if (const IWInteractable* Interactable = Cast<IWInteractable>(Target))
        {
            FText Key = WUITheme::Text(TEXT("Interact.Default"));
            if (const auto* PC = Cast<AWPlayerController>(Controller.Get()); PC && PC->MainMappingContext)
                for (const auto& Mapping : PC->MainMappingContext->GetMappings())
                    if (Mapping.Action == PC->InteractionAction) { Key = Mapping.Key.GetDisplayName(); break; }
            Interaction = FText::Format(WUITheme::Text(TEXT("Interact.Key")), Key, Interactable->GetInteractionText(Character));
        }
    }
    HUDView.Interaction = Interaction;
    RefreshViews();
}

void UWMissionUIBridge::LoadRegistry()
{
	if (bRegistryRequested)
		return;
	bRegistryRequested = true;
	const FSoftObjectPath Path = GetDefault<UWUIScreenSettings>()->ScreenTable.ToSoftObjectPath();
	if (Path.IsNull())
	{
		ReportRegistrationError(TEXT("화면 등록 테이블 설정이 없습니다."));
		return;
	}
	const uint64 Token = Lifetime;
	TableLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, Token, Path]()
	{
		if (!bActive || Lifetime != Token || !Controller.IsValid() || Controller->GetWorld() != GetWorld())
			return;
		Registry = Cast<UDataTable>(Path.ResolveObject());
		if (!Registry || Registry->GetRowStruct() != FWUIScreenDefinition::StaticStruct())
		{
			Registry = nullptr;
			ReportRegistrationError(TEXT("화면 테이블 로드 실패 또는 행 타입 오류입니다."));
			return;
		}
		RefreshScreens();
	}));
}

void UWMissionUIBridge::RefreshScreens()
{
	if (!bActive)
		return;
	if ((IsMissionActive() || StationMode.IsValid()) && !HasResult())
	{
		CloseScreen(true);
		if (Registry && !bHUDRequested)
			LoadScreen(false);
	}
	else if (IsMissionActive() && HasResult())
	{
		CloseScreen(false);
		if (Registry && !bResultRequested)
			LoadScreen(true);
	}
	else
	{
		CloseScreen(false);
		CloseScreen(true);
	}
}

void UWMissionUIBridge::LoadScreen(bool bResult)
{
	(bResult ? bResultRequested : bHUDRequested) = true;
	const FName Id = bResult ? TEXT("Mission.Result") : IsMissionActive() ? TEXT("Mission.HUD") : TEXT("Station.HUD");
	const auto* Row = Registry->FindRow<FWUIScreenDefinition>(Id, TEXT("Mission UI"), false);
	const EWUIScreenLayer Expected = bResult ? EWUIScreenLayer::Result : EWUIScreenLayer::HUD;
	if (!Row || Row->Layer != Expected || Row->WidgetClass.IsNull())
	{
		ReportRegistrationError(FString::Printf(TEXT("화면 %s 행·레이어·클래스 설정이 올바르지 않습니다."), *Id.ToString()));
		return;
	}
	const FSoftObjectPath Path = Row->WidgetClass.ToSoftObjectPath();
	const int32 Z = (bResult ? 100 : 0) + FMath::Clamp(Row->ZOrder, 0, 100);
	const uint64 Token = Lifetime;
	const uint64 Request = ++(bResult ? ResultRequest : HUDRequest);
	auto& Handle = bResult ? ResultLoad : HUDLoad;
	Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, FStreamableDelegate::CreateWeakLambda(this, [this, bResult, Token, Request, Path, Z]()
	{
		// 취소가 늦게 반영돼도 월드·화면 세대와 현재 상태를 함께 검사한다. 캡처한 과거 값은 쓰지 않는다.
		if (!bActive || Token != Lifetime || Request != (bResult ? ResultRequest : HUDRequest) ||
			!Controller.IsValid() || Controller->GetWorld() != GetWorld() || (!IsMissionActive() && !StationMode.IsValid()) || HasResult() != bResult)
			return;
		UClass* Class = Cast<UClass>(Path.ResolveObject());
		UClass* Contract = bResult ? UWMissionResultWidget::StaticClass() : UWMissionHUDWidget::StaticClass();
		if (!Class || !Class->IsChildOf(Contract) || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			ReportRegistrationError(FString::Printf(TEXT("위젯 로드 실패 또는 표시 계약 불일치: %s"), *Path.ToString()));
			return;
		}
		if (bResult)
		{
			ResultWidget = CreateWidget<UWMissionResultWidget>(Controller.Get(), Class);
			if (ResultWidget)
			{
				ResultWidget->OnReturnRequested.AddUObject(this, &ThisClass::RequestReturn);
				ResultWidget->ApplySnapshot(ResultView);
				if (!ResultWidget->AddToPlayerScreen(Z))
				{
					ResultWidget->OnReturnRequested.RemoveAll(this);
					ResultWidget = nullptr;
					ReportRegistrationError(TEXT("결과 화면을 로컬 뷰포트에 연결하지 못했습니다."));
					return;
				}
				FInputModeGameAndUI Input;
				Input.SetWidgetToFocus(ResultWidget->TakeWidget());
				Input.SetHideCursorDuringCapture(false);
				Controller->SetInputMode(Input);
				bResultInput = true;
			}
		}
		else
		{
			HUDWidget = CreateWidget<UWMissionHUDWidget>(Controller.Get(), Class);
			if (HUDWidget)
			{
				HUDWidget->OnLoadoutRequested.AddWeakLambda(this, [this]() { OnLoadoutRequested.Broadcast(); });
				HUDWidget->OnInventoryRequested.AddWeakLambda(this, [this]() { OnInventoryRequested.Broadcast(); });
				HUDWidget->ApplySnapshot(HUDView);
				if (!HUDWidget->AddToPlayerScreen(Z))
				{
					HUDWidget = nullptr;
					ReportRegistrationError(TEXT("HUD를 로컬 뷰포트에 연결하지 못했습니다."));
					return;
				}
			}
		}
		if (bResult ? !ResultWidget : !HUDWidget)
		{
			ReportRegistrationError(TEXT("등록 위젯을 생성하지 못했습니다."));
			return;
		}
		UE_LOG(LogTemp, Log, TEXT("UISystem Created Screen=%s Class=%s Mission=%s Progress=%d/%d Health=%.0f/%.0f"),
			bResult ? TEXT("Mission.Result") : TEXT("Mission.HUD"), *GetNameSafe(Class), *HUDView.MissionId.ToString(),
			HUDView.CompletedObjectives, HUDView.RequiredObjectives, HUDView.Health, HUDView.MaxHealth);
	}));
}

void UWMissionUIBridge::CloseScreen(bool bResult)
{
	if (bResult)
	{
		++ResultRequest;
		bResultRequested = false;
		if (ResultLoad)
			ResultLoad->CancelHandle();
		ResultLoad.Reset();
		if (ResultWidget)
		{
			ResultWidget->OnReturnRequested.RemoveAll(this);
			ResultWidget->RemoveFromParent();
			ResultWidget = nullptr;
		}
		if (bResultInput && Controller.IsValid())
		{
			FInputModeGameOnly Input;
			Input.SetConsumeCaptureMouseDown(false);
			Controller->SetInputMode(Input);
		}
		bResultInput = false;
	}
	else
	{
		++HUDRequest;
		bHUDRequested = false;
		if (HUDLoad)
			HUDLoad->CancelHandle();
		HUDLoad.Reset();
		if (HUDWidget)
		{
			HUDWidget->RemoveFromParent();
			HUDWidget = nullptr;
		}
	}
}

void UWMissionUIBridge::RequestReturn()
{
	if (!bActive || !Controller.IsValid() || Controller->GetWorld() != GetWorld())
		return;
	// 버튼/R 모두 같은 기존 검증을 거친다. UI의 표시 가능 여부를 실행 권한으로 사용하지 않는다.
	if (auto* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>())
		Mode->TryReturnToStation(Controller.Get());
}

void UWMissionUIBridge::ReportRegistrationError(const FString& Message)
{
	UE_LOG(LogTemp, Warning, TEXT("UISystem %s"), *Message);
}

void UWMissionUIBridge::Shutdown()
{
	// 취소와 별개로 세대를 먼저 바꿔 이전 월드의 지연 콜백을 무효화한다.
	bActive = false;
	++Lifetime;
	CloseScreen(false);
	CloseScreen(true);
	HandleMenuClosed();
	if (StationMode.IsValid())
	{
		StationMode->OnMissionBoardRequested.RemoveAll(this);
	}
	if (MenuHost.IsValid())
	{
		MenuHost->OnOpened.RemoveAll(this);
		MenuHost->OnClosed.RemoveAll(this);
	}
	StationMode.Reset();
	if (Controller.IsValid())
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	if (MissionState.IsValid())
		MissionState->OnMissionStateChanged.Remove(MissionHandle);
	if (HealthSource.IsValid())
		HealthSource->OnHealthChanged.Remove(HealthHandle);
	if (SkillSource.IsValid())
	{
		SkillSource->OnMissionSpellEnhanced.RemoveAll(this);
		SkillSource->OnLoadoutChanged.RemoveAll(this);
	}
	SkillSource.Reset();
	if (GetWorld())
	{
		GetWorld()->GameStateSetEvent.Remove(GameStateHandle);
		GetWorld()->GetTimerManager().ClearTimer(InteractionTimer);
	}
	if (TableLoad)
		TableLoad->CancelHandle();
	TableLoad.Reset();
	Registry = nullptr;
	bRegistryRequested = false;
	Controller.Reset();
	MenuHost.Reset();
	MissionState.Reset();
	HealthSource.Reset();
	MissionStatus = FWMissionStatus();
	HUDView = FWMissionHUDView();
	ResultView = FWMissionResultView();
}

void UWMissionUIBridge::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
