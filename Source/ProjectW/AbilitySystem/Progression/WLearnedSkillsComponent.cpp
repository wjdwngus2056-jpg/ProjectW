// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WLearnedSkillsComponent.h"
#include "Engine/LocalPlayer.h"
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
		for (const auto& Entry : Progression->GetState().CircleNodes)
			if (const auto* Ability = Benefits.AbilitiesByNode.Find(Entry.Value))
				Classes.Add(Entry.Key, *Ability);
		if (!Skills->ApplyCircleLoadout(Classes))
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
}

void UWLearnedSkillsComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	Super::EndPlay(Reason);
}
