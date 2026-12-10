// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WLearnedSkillsComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"

UWLearnedSkillsComponent::UWLearnedSkillsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWLearnedSkillsComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const auto* Pawn = Cast<APawn>(GetOwner()))
		BindToController(Pawn->GetController());
}

void UWLearnedSkillsComponent::BindToController(AController* Controller)
{
	Unbind();
	const auto* PC = Cast<APlayerController>(Controller);
	ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
	if (!Player || !HasBegunPlay())
		return;
	Progression = Player->GetSubsystem<UWPlayerProgression>();
	if (Progression.IsValid())
	{
		ChangeHandle = Progression->OnChanged.AddUObject(this, &ThisClass::Refresh);
		Refresh();
	}
}

void UWLearnedSkillsComponent::Refresh()
{
	if (!Progression.IsValid() || !Progression->IsReady())
		return;
	Benefits = Progression->GetBenefits();
	if (auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>())
	{
		TMap<FName, TSubclassOf<UWAbility>> Classes;
		TMap<FName, TSubclassOf<UWAbility>> Utilities;
		for (const auto& Entry : Progression->GetState().CircleNodes)
			if (const auto* Ability = Benefits.AbilitiesByNode.Find(Entry.Value))
				Classes.Add(Entry.Key, *Ability);
		for (const auto& Entry : Progression->GetState().HotbarNodes)
		{
			const auto* Basic = Progression->GetLoadoutRules().GetBasicSkills().Find(Entry.Value);
			if (Basic && !Basic->bUsesCircle)
				if (const auto* Ability = Benefits.AbilitiesByNode.Find(Entry.Value))
					Utilities.Add(Entry.Key, *Ability);
		}
		if (!Skills->ApplyCircleLoadout(Classes, Utilities))
			UE_LOG(LogWProgression, Warning, TEXT("Circle loadout application deferred"));
	}
}

void UWLearnedSkillsComponent::Unbind()
{
	if (Progression.IsValid())
		Progression->OnChanged.Remove(ChangeHandle);
	ChangeHandle.Reset();
	Progression.Reset();
	Benefits = FWSkillTreeBenefits();
	RescueSpeedUntil = 0;
	LastMeleeAbility = NAME_None;
}

FWSkillTreeBenefits UWLearnedSkillsComponent::ReadBenefits(const AActor* Owner)
{
	const auto* Learned = Owner ? Owner->FindComponentByClass<UWLearnedSkillsComponent>() : nullptr;
	return Learned ? Learned->Benefits : FWSkillTreeBenefits();
}

void UWLearnedSkillsComponent::NotifyRescueSuccess()
{
	// 구조 객체의 최초 완료 수락 뒤 호출한다. 반복 요청은 이동 가속을 연장하지 않는다.
	if (GetWorld() && Benefits.RescueSpeedBonus > 0)
		RescueSpeedUntil = GetWorld()->GetTimeSeconds() + Benefits.RescueSpeedSeconds;
}

float UWLearnedSkillsComponent::GetMovementMultiplier() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < RescueSpeedUntil ? 1 + Benefits.RescueSpeedBonus : 1;
}

float UWLearnedSkillsComponent::GetComboMultiplier(FName AbilityId, const FWSkillTreeBenefits& Snapshot) const
{
	return GetWorld() && !LastMeleeAbility.IsNone() && LastMeleeAbility != AbilityId &&
		GetWorld()->GetTimeSeconds() - LastMeleeHitTime <= Snapshot.ComboWindowSeconds ? 1 + Snapshot.ComboDamageBonus : 1;
}

void UWLearnedSkillsComponent::RecordMeleeResult(FName AbilityId, bool bHit, bool bConsumedCombo)
{
	// 두 번째 타격에서 한 쌍을 소비한다. 빗나감도 연속 명중을 끊는다.
	LastMeleeAbility = bHit && !bConsumedCombo ? AbilityId : NAME_None;
	LastMeleeHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1000;
}

void UWLearnedSkillsComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	Super::EndPlay(Reason);
}
