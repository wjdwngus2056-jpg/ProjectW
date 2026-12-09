// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_Scout.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Recon, "Skill.Type.Recon");

UWAbility_Scout::UWAbility_Scout()
{
	AbilityId = TEXT("Scout");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 12;
	AbilityTags.AddTag(TAG_WSkill_Type_Recon);
}

bool UWAbility_Scout::CanActivateCustom(const FWAbilityContext& Context) const
{
	return IsValid(GetAbilityOwner()) && FMath::IsFinite(Radius) && Radius > 0 &&
		FMath::IsFinite(Duration) && Duration > 0 && Duration <= 60;
}

void UWAbility_Scout::OnActivate(const FWAbilityContext& Context)
{
	if (!CommitAbility(Context.ExecutionId))
		return;
	EndsAt = GetWorld()->GetTimeSeconds() + Duration;
	MarkThreats(Context.ExecutionId);
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &ThisClass::MarkThreats, Context.ExecutionId), 0.1f, true);
}

void UWAbility_Scout::MarkThreats(uint64 ExecutionId)
{
	if (!IsCommittedExecution(ExecutionId))
		return;
	if (GetWorld()->GetTimeSeconds() >= EndsAt)
	{
		EndAbility(ExecutionId);
		return;
	}
	// 기존 프로토타입 표현을 재사용한다. 짧은 표시 수명으로 취소·사망·월드 종료 뒤 남지 않는다.
	AActor* Owner = GetAbilityOwner();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		if (WCombatQueries::IsLivingHostile(Owner, *It) &&
			FVector::DistSquared(Owner->GetActorLocation(), It->GetActorLocation()) <= FMath::Square(Radius))
			DrawDebugSphere(GetWorld(), It->GetActorLocation() + FVector(0, 0, 100), 55, 12, FColor::Yellow, false, 0.12f, 1, 3);
}
