// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireStateComponent.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"

UWFireStateComponent::UWFireStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	RequiredSuppressionTag = WSkillElementTags::Water;
}

void UWFireStateComponent::BeginPlay()
{
	Super::BeginPlay();
	// 새 월드에서만 정의값으로 시작한다. 재발화는 내구도를 초기화하지 않는다.
	MaximumIntensity = FMath::IsFinite(MaximumIntensity) ? FMath::Max(1.0f, MaximumIntensity) : 100;
	MaximumBurnResistance = FMath::IsFinite(MaximumBurnResistance) ? FMath::Max(1.0f, MaximumBurnResistance) : 120;
	Intensity = 0;
	BurnResistance = MaximumBurnResistance;
	if (bStartsBurning)
		TryIgnite();
}

bool UWFireStateComponent::CanIgnite() const
{
	return bSimulationEnabled && HasBegunPlay() && IsExtinguished() && !IsBurnedOut();
}

bool UWFireStateComponent::TryIgnite()
{
	if (!CanIgnite())
		return false;

	Intensity = MaximumIntensity;
	SpreadElapsed = 0;
	SetComponentTickEnabled(true);
	UE_LOG(LogTemp, Log, TEXT("Fire Ignited Actor=%s Resistance=%.1f"), *GetNameSafe(GetOwner()), BurnResistance);
	return true;
}

float UWFireStateComponent::TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount)
{
	if (!bSimulationEnabled || !RequiredSuppressionTag.IsValid() || !SkillTags.HasTag(RequiredSuppressionTag) ||
		!FMath::IsFinite(Amount) || Amount <= 0 || IsExtinguished() || IsBurnedOut())
		return 0;

	const float Applied = FMath::Min(Intensity, Amount);
	Intensity -= Applied;
	UE_LOG(LogTemp, Log, TEXT("Fire SkillSuppression Actor=%s Amount=%.1f Intensity=%.1f Resistance=%.1f"),
		*GetNameSafe(GetOwner()), Applied, Intensity, BurnResistance);
	if (IsExtinguished())
	{
		// 스킬 진압은 내구도를 회복시키지 않는다. 잔여 내구도가 있으면 이후 확산으로 재발화할 수 있다.
		SetComponentTickEnabled(false);
		SpreadElapsed = 0;
	}
	return Applied;
}

void UWFireStateComponent::SetSimulationEnabled(bool bEnabled)
{
	bSimulationEnabled = bEnabled;
	SpreadElapsed = 0;
	SetComponentTickEnabled(bEnabled && !IsExtinguished() && !IsBurnedOut());
}

void UWFireStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bSimulationEnabled || IsExtinguished() || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0)
		return;

	if (!FMath::IsFinite(BurnResistanceLossPerSecond) || BurnResistanceLossPerSecond <= 0)
		return;

	BurnResistance = FMath::Max(0.0f, BurnResistance - BurnResistanceLossPerSecond * DeltaTime);
	if (IsBurnedOut())
	{
		// 완전연소는 영구적인 소실 상태다. 화염을 끄고 확산도 종료하여 재만 남긴다.
		Intensity = 0;
		SetComponentTickEnabled(false);
		UE_LOG(LogTemp, Log, TEXT("Fire BurnedOut Actor=%s"), *GetNameSafe(GetOwner()));
		return;
	}

	WFirePropagation::TickSpread(GetOwner(), DeltaTime, SpreadElapsed, SpreadSettings);
}

void UWFireStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetSimulationEnabled(false);
	Super::EndPlay(EndPlayReason);
}
