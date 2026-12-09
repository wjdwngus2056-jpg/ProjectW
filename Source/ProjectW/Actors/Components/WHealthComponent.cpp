// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WHealthComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"

UWHealthComponent::UWHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	// 현재값은 새 Actor 수명에서 초기화하고 설정 오류로 시작부터 사망하지 않게 한다.
	Health = FMath::IsFinite(MaxHealth) ? FMath::Max(1.0f, MaxHealth) : 100.0f;
	MaxHealth = Health;
	GetOwner()->OnTakeAnyDamage.AddDynamic(this, &ThisClass::HandleDamage);
	OnHealthChanged.Broadcast(Health, MaxHealth);
}

void UWHealthComponent::SetMaxHealth(float NewMaxHealth)
{
	if (!FMath::IsFinite(NewMaxHealth) || NewMaxHealth < 1 || MaxHealth == NewMaxHealth)
		return;

	// 최대값 조정은 회복이나 부활을 일으키지 않는다.
	MaxHealth = NewMaxHealth;
	Health = FMath::Min(Health, MaxHealth);
	OnHealthChanged.Broadcast(Health, MaxHealth);
}

bool UWHealthComponent::TryRestoreHealth(float Amount)
{
	if (!CanReceiveHealing() || !FMath::IsFinite(Amount) || Amount <= 0)
		return false;
	const float Applied = FMath::Min(MaxHealth - Health, Amount);
	Health += Applied;
	UE_LOG(LogTemp, Log, TEXT("FirstAid Target=%s Restored=%.1f Health=%.1f"), *GetNameSafe(GetOwner()), Applied, Health);
	OnHealthChanged.Broadcast(Health, MaxHealth);
	return true;
}

void UWHealthComponent::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* Type,
	AController* Instigator, AActor* Causer)
{
	// 투사체는 소유자, 직접 공격은 가해 Actor를 근거로 한다. AI 판단만으로 피해를 승인하지 않는다.
	AActor* Source = IsValid(Causer) && Causer->FindComponentByClass<UWCombatTeamComponent>() ? Causer :
		(IsValid(Causer) ? Causer->GetOwner() : nullptr);
	if (!Source && IsValid(Instigator))
		Source = Instigator->GetPawn();

	if (!bDamageEnabled || bDead || !FMath::IsFinite(Damage) || Damage <= 0 ||
		!UWCombatTeamComponent::AreHostile(Source, GetOwner()))
		return;

	const float Reduction = GetWorld()->GetTimeSeconds() < ProtectionUntil ? ProtectionReduction : 0;
	const float Applied = FMath::Min(Health, Damage * (1 - Reduction));
	Health -= Applied;
	// 사망 플래그와 실행 차단을 먼저 확정하여 알림 중 재진입 피해를 막는다.
	bDead = Health <= 0;
	if (bDead)
	{
		if (auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>())
			Skills->SetSkillsEnabled(false);
	}
	UE_LOG(LogTemp, Log, TEXT("Combat Damage Target=%s Damage=%.1f Health=%.1f Dead=%d"), *GetNameSafe(GetOwner()), Applied, Health, bDead);
	OnDamaged.Broadcast(Applied, Source);
	OnHealthChanged.Broadcast(Health, MaxHealth);

	if (bDead)
		OnDied.Broadcast();
}

bool UWHealthComponent::TryApplyProtection(float Reduction, float Seconds)
{
	if (!bDamageEnabled || bDead || !GetWorld() || !FMath::IsFinite(Reduction) || Reduction <= 0 || Reduction > 0.9f ||
		!FMath::IsFinite(Seconds) || Seconds <= 0 || Seconds > 60)
		return false;
	const double Now = GetWorld()->GetTimeSeconds();
	ProtectionReduction = Now < ProtectionUntil ? FMath::Max(ProtectionReduction, Reduction) : Reduction;
	ProtectionUntil = FMath::Max(ProtectionUntil, Now + Seconds);
	return true;
}

void UWHealthComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	// 월드 제거 이후 이전 체력 알림이 남지 않게 정리한다.
	GetOwner()->OnTakeAnyDamage.RemoveDynamic(this, &ThisClass::HandleDamage);
	OnDamaged.Clear();
	OnDied.Clear();
	OnHealthChanged.Clear();
	Super::EndPlay(Reason);
}
