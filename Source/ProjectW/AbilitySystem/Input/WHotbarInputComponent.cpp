// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WHotbarInputComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "PlayerMappableKeySettings.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Core/Framework/WPlayerController.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"

void UWHotbarInputAction::Configure(FName Slot, const FText& Label)
{
	PlayerMappableKeySettings = NewObject<UPlayerMappableKeySettings>(this);
	PlayerMappableKeySettings->Name = Slot;
	PlayerMappableKeySettings->DisplayName = Label;
	PlayerMappableKeySettings->DisplayCategory = FText::FromString(TEXT("술법 단축바"));
}

void UWHotbarInputComponent::BindInput(UEnhancedInputComponent* Input)
{
	Shutdown();
	const auto* Pawn = Cast<APawn>(GetOwner());
	auto* PC = Pawn ? Cast<AWPlayerController>(Pawn->GetController()) : nullptr;
	auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
	auto* Progress = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (!Input || !Player || !Progress || !Progress->IsReady())
		return;
	Subsystem = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	auto* Settings = Subsystem.IsValid() ? Subsystem->GetUserSettings() : nullptr;
	if (!Settings)
		return;
	BoundInput = Input;
	Context = NewObject<UInputMappingContext>(this);
	for (FName Slot : Progress->GetLoadoutRules().OrderedHotbar())
	{
		const auto& Row = Progress->GetLoadoutRules().GetHotbar()[Slot];
		auto* Action = NewObject<UWHotbarInputAction>(this);
		Action->Configure(Slot, Row.DisplayName);
		Actions.Add(Action);
		Context->MapKey(Action, Row.DefaultKey);
		BindingHandles.Add(Input->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::Press, Slot).GetHandle());
		BindingHandles.Add(Input->BindAction(Action, ETriggerEvent::Completed, this, &ThisClass::Release, Slot).GetHandle());
		BindingHandles.Add(Input->BindAction(Action, ETriggerEvent::Canceled, this, &ThisClass::Release, Slot).GetHandle());
	}
	// 저장된 키는 안정적인 매핑 이름으로 복구한다. 서클/단축바 저장과 키 프로필은 독립적이다.
	if (!Settings->RegisterInputMappingContext(Context))
	{
		UE_LOG(LogWSkills, Error, TEXT("Hotbar input mapping registration failed"));
		Shutdown();
		return;
	}
	// 새 공통 상호작용 키와 충돌하는 구형 저장만 보정한다. 유효한 사용자 재지정은 먼저 보존한다.
	TSet<FKey> UsedKeys;
	TArray<FName> RepairSlots;
	for (FName Slot : Progress->GetLoadoutRules().OrderedHotbar())
	{
		const FKey Current = GetKey(Slot);
		if (IsReserved(Current) || UsedKeys.Contains(Current))
			RepairSlots.Add(Slot);
		else
			UsedKeys.Add(Current);
	}
	for (FName Slot : RepairSlots)
	{
		FKey Replacement = Progress->GetLoadoutRules().GetHotbar()[Slot].DefaultKey;
		if (IsReserved(Replacement) || UsedKeys.Contains(Replacement))
		{
			Replacement = FKey();
			for (FName Candidate : Progress->GetLoadoutRules().OrderedHotbar())
			{
				const FKey Key = Progress->GetLoadoutRules().GetHotbar()[Candidate].DefaultKey;
				if (!IsReserved(Key) && !UsedKeys.Contains(Key))
				{
					Replacement = Key;
					break;
				}
			}
		}
		if (!Replacement.IsValid())
		{
			UE_LOG(LogWSkills, Error, TEXT("Hotbar has no unreserved default key Slot=%s"), *Slot.ToString());
			Shutdown();
			return;
		}
		FMapPlayerKeyArgs Args;
		Args.MappingName = Slot;
		Args.Slot = EPlayerMappableKeySlot::First;
		Args.NewKey = Replacement;
		FGameplayTagContainer Failures;
		Settings->MapPlayerKey(Args, Failures);
		if (!Failures.IsEmpty())
		{
			UE_LOG(LogWSkills, Error, TEXT("Hotbar key repair failed Slot=%s"), *Slot.ToString());
			Shutdown();
			return;
		}
		UsedKeys.Add(Replacement);
		UE_LOG(LogWSkills, Log, TEXT("Hotbar repaired reserved/duplicate key Slot=%s Key=%s"), *Slot.ToString(), *Replacement.ToString());
	}
	if (!RepairSlots.IsEmpty())
		Settings->SaveSettings();
	Subsystem->AddMappingContext(Context, 100);
	UE_LOG(LogWSkills, Log, TEXT("Hotbar input ready mappings=%d"), Actions.Num());
	OnChanged.Broadcast();
}

FKey UWHotbarInputComponent::GetKey(FName Slot) const
{
	const auto* Settings = Subsystem.IsValid() ? Subsystem->GetUserSettings() : nullptr;
	const auto* Mapping = Settings ? Settings->FindCurrentMappingForSlot(Slot, EPlayerMappableKeySlot::First) : nullptr;
	return Mapping ? Mapping->GetCurrentKey() : FKey();
}

bool UWHotbarInputComponent::IsReserved(FKey Key) const
{
	if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key.IsModifierKey())
		return true;
	if (Key == EKeys::I || Key == EKeys::K || Key == EKeys::Escape || Key == EKeys::Tilde)
		return true;
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<AWPlayerController>(Pawn->GetController()) : nullptr;
	if (PC && PC->MainMappingContext)
		for (const auto& Mapping : PC->MainMappingContext->GetMappings())
			if (Mapping.Key == Key && Mapping.Action != PC->BasicAttackAction && Mapping.Action != PC->SpecialAttackAction)
				return true;
	return false;
}

bool UWHotbarInputComponent::TrySetKey(FName Slot, FKey Key, FText& Reason)
{
	auto* Settings = Subsystem.IsValid() ? Subsystem->GetUserSettings() : nullptr;
	if (!Settings || !GetKey(Slot).IsValid() || IsReserved(Key))
	{
		Reason = FText::FromString(TEXT("이동·상호작용·메뉴 키와 보조 키는 사용할 수 없습니다."));
		return false;
	}
	for (const UWHotbarInputAction* Action : Actions)
	{
		const FName Other = Action->GetPlayerMappableKeySettings()->Name;
		if (Other != Slot && GetKey(Other) == Key)
		{
			Reason = FText::FromString(TEXT("이미 다른 단축바에서 사용하는 키입니다."));
			return false;
		}
	}
	FMapPlayerKeyArgs Args;
	Args.MappingName = Slot;
	Args.Slot = EPlayerMappableKeySlot::First;
	Args.NewKey = Key;
	FGameplayTagContainer Failures;
	Settings->MapPlayerKey(Args, Failures);
	if (!Failures.IsEmpty())
	{
		Reason = FText::FromString(TEXT("키 설정을 적용하지 못했습니다."));
		return false;
	}
	Settings->SaveSettings();
	Subsystem->RequestRebuildControlMappings();
	Reason = FText::FromString(TEXT("단축바 키 설정을 적용했습니다."));
	OnChanged.Broadcast();
	return true;
}

void UWHotbarInputComponent::Press(FName Slot)
{
	auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<AWPlayerController>(Pawn->GetController()) : nullptr;
	auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
	const auto* Progress = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	auto* Skills = Pawn ? Pawn->FindComponentByClass<UWSkillComponent>() : nullptr;
	if (!PC || PC->IsMoveInputIgnored() || !Progress || !Progress->IsReady() || !Skills)
		return;
	const FName Node = Progress->GetState().HotbarNodes.FindRef(Slot);
	const auto Benefits = Progress->GetBenefits();
	const auto* Class = Benefits.AbilitiesByNode.Find(Node);
	const auto* Basic = Progress->GetLoadoutRules().GetBasicSkills().Find(Node);
	if (!Class || !Basic || Basic->HotbarSlotId != Slot ||
		(Basic->bUsesCircle && !Progress->GetState().CircleNodes.FindKey(Node)))
		return;

	FWAbilityContext Request;
	if (!ReadAim(Request))
	{
		return;
	}
	Request.AimSource = FWReadAbilityAim::CreateUObject(this, &ThisClass::ReadAim);
	const FName AbilityId = Class->GetDefaultObject()->GetAbilityId();
	const auto Result = Skills->TryActivateAbility(AbilityId, Request);
	if (Result.IsAccepted())
	{
		Executions.Add(Slot, { AbilityId, Result.ExecutionId });
	}
}

bool UWHotbarInputComponent::ReadAim(FWAbilityAim& OutAim) const
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* PC = Pawn ? Cast<AWPlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored())
	{
		return false;
	}

	OutAim.AimDirection = Pawn->GetActorForwardVector();
	PC->TryGetCursorAimDirection(OutAim.AimDirection);

	// 실제 표면 좌표를 전달하면 각 스킬이 자기 충돌 형태에 맞게 조준을 계산할 수 있다.
	FHitResult Hit;
	if (PC->TryGetCursorSurfaceHit(Hit))
	{
		OutAim.AimLocation = Hit.ImpactPoint;
		OutAim.AimSurfaceNormal = Hit.ImpactNormal;
		OutAim.bHasAimLocation = true;
	}

	// 방향 근접 공격이 바닥 Actor를 강제 대상으로 오해하지 않도록 명시 대상은 비워 둔다.
	return true;
}

void UWHotbarInputComponent::Release(FName Slot)
{
	if (const auto* Execution = Executions.Find(Slot))
		if (auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>())
			Skills->ReleaseAbility(Execution->Key, Execution->Value);
	Executions.Remove(Slot);
}

void UWHotbarInputComponent::Shutdown()
{
	TArray<FName> Slots;
	Executions.GetKeys(Slots);
	for (FName Slot : Slots)
		Release(Slot);
	if (BoundInput.IsValid())
		for (uint32 Handle : BindingHandles)
			BoundInput->RemoveBindingByHandle(Handle);
	if (Subsystem.IsValid() && Context)
	{
		Subsystem->RemoveMappingContext(Context);
		if (auto* Settings = Subsystem->GetUserSettings())
			Settings->UnregisterInputMappingContext(Context);
	}
	BindingHandles.Empty();
	BoundInput.Reset();
	Subsystem.Reset();
	Context = nullptr;
	Actions.Empty();
}

void UWHotbarInputComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	OnChanged.Clear();
	Super::EndPlay(Reason);
}
