// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireStateComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"

DEFINE_LOG_CATEGORY(LogWFire);

UWFireStateComponent::UWFireStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	RequiredSuppressionTag = WSkillElementTags::Water;
}

void UWFireStateComponent::BeginPlay()
{
	Super::BeginPlay();
	if (HasExplicitSurface() && !GetSurfacePrimitive())
	{
		// 잘못된 연결을 건물 전체 상태로 대체하지 않는다. 다른 부위/벽의 오발화를 막는다.
		UE_LOG(LogWFire, Error, TEXT("Fire surface reference invalid Actor=%s State=%s"), *GetNameSafe(GetOwner()), *GetName());
		bSimulationEnabled = false;
	}
	// 새 월드에서만 정의값으로 시작한다. 재발화는 내구도를 초기화하지 않는다.
	MaximumIntensity = FMath::IsFinite(MaximumIntensity) ? FMath::Max(1.0f, MaximumIntensity) : 100;
	MaximumBurnResistance = FMath::IsFinite(MaximumBurnResistance) ? FMath::Max(1.0f, MaximumBurnResistance) : 120;
	Intensity = 0;
	BurnResistance = MaximumBurnResistance;
	ReignitionAllowedTime = 0;
	if (bStartsBurning)
		TryIgnite();
}

bool UWFireStateComponent::HasExplicitSurface() const
{
	return !SurfaceComponent.ComponentProperty.IsNone() || !SurfaceComponent.PathToComponent.IsEmpty() ||
		SurfaceComponent.OverrideComponent.IsValid() || SurfaceComponent.OtherActor.IsValid();
}

UPrimitiveComponent* UWFireStateComponent::GetSurfacePrimitive() const
{
	auto* Surface = Cast<UPrimitiveComponent>(SurfaceComponent.GetComponent(GetOwner()));
	return IsValid(Surface) && Surface->GetOwner() == GetOwner() ? Surface : nullptr;
}

FBox UWFireStateComponent::GetSurfaceBounds() const
{
	if (const auto* Surface = GetSurfacePrimitive())
		return Surface->Bounds.GetBox();
	const FVector Origin = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	return FBox(Origin, Origin);
}

UWFireStateComponent* UWFireStateComponent::FindForSurface(const UPrimitiveComponent* Surface)
{
	AActor* Owner = IsValid(Surface) ? Surface->GetOwner() : nullptr;
	if (!Owner)
		return nullptr;
	TInlineComponentArray<UWFireStateComponent*> States(Owner);
	UWFireStateComponent* Match = nullptr;
	UWFireStateComponent* Legacy = nullptr;
	int32 LegacyCount = 0;
	for (UWFireStateComponent* State : States)
	{
		if (State->HasExplicitSurface())
		{
			if (State->GetSurfacePrimitive() == Surface)
			{
				// 하나의 부위에 상태를 중복 연결하면 배열 순서로 임의 선택하지 않는다.
				if (Match)
					return nullptr;
				Match = State;
			}
		}
		else
		{
			Legacy = State;
			++LegacyCount;
		}
	}
	return Match ? Match : States.Num() == 1 && LegacyCount == 1 ? Legacy : nullptr;
}

bool UWFireStateComponent::CanIgnite() const
{
	return bSimulationEnabled && (!HasExplicitSurface() || GetSurfacePrimitive()) && HasBegunPlay() && IsExtinguished() && !IsBurnedOut() &&
		GetReignitionCooldownRemaining() <= 0;
}

float UWFireStateComponent::GetReignitionCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? static_cast<float>(FMath::Max(0.0, ReignitionAllowedTime - World->GetTimeSeconds())) : 0;
}

bool UWFireStateComponent::TryIgniteWithProbability(float Probability)
{
	// 대기 중에는 확률을 굴리거나 나중 발화를 예약하지 않는다. 0%는 항상 거부하고 100%는 항상 수락한다.
	if (!CanIgnite() || !FMath::IsFinite(Probability) || Probability <= 0 || Probability > 1 ||
		(Probability < 1 && FMath::FRand() >= Probability))
		return false;

	return TryIgnite();
}

bool UWFireStateComponent::TryApplySkillIgnition(const FGameplayTagContainer& SkillTags, const FWFireIgnitionChance& Chance)
{
	if (!SkillTags.HasTag(WSkillElementTags::Fire) || !Chance.IsValid())
		return false;

	return TryIgniteWithProbability(Chance.GetProbability());
}

bool UWFireStateComponent::TryIgnite()
{
	if (!CanIgnite())
		return false;

	Intensity = MaximumIntensity;
	SpreadElapsed = 0;
	SetComponentTickEnabled(true);
	UE_LOG(LogWFire, Log, TEXT("Fire Ignited Actor=%s State=%s Surface=%s Resistance=%.1f"),
		*GetNameSafe(GetOwner()), *GetName(), *GetNameSafe(GetSurfacePrimitive()), BurnResistance);
	OnAppearanceChanged.Broadcast();
	return true;
}

float UWFireStateComponent::TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount, float ExtraReignitionDelay)
{
	if (!bSimulationEnabled || !RequiredSuppressionTag.IsValid() || !SkillTags.HasTag(RequiredSuppressionTag) ||
		!FMath::IsFinite(Amount) || Amount <= 0 || IsExtinguished() || IsBurnedOut())
		return 0;

	const float Applied = FMath::Min(Intensity, Amount);
	Intensity -= Applied;
	UE_LOG(LogWFire, Verbose, TEXT("Fire SkillSuppression Actor=%s Amount=%.1f Intensity=%.1f Resistance=%.1f"),
		*GetNameSafe(GetOwner()), Applied, Intensity, BurnResistance);
	if (IsExtinguished())
	{
		// 대상이 대기 시각을 소유하여 모든 이웃·몬스터·화염 스킬의 즉시 재점화를 동일하게 차단한다.
		const float Delay = FMath::IsFinite(ReignitionDelay) ? FMath::Max(0.0f, ReignitionDelay) : 5;
		// 낙수격이 실제로 끈 최초 전이에만 가산한다. 꺼진 표면 반복 타격은 연장하지 않는다.
		const float Extra = FMath::IsFinite(ExtraReignitionDelay) ? FMath::Clamp(ExtraReignitionDelay, 0.0f, 60.0f) : 0;
		ReignitionAllowedTime = GetWorld()->GetTimeSeconds() + Delay + Extra;
		SetComponentTickEnabled(false);
		SpreadElapsed = 0;
		UE_LOG(LogWFire, Log, TEXT("Fire Extinguished Actor=%s ReignitionDelay=%.1f"), *GetNameSafe(GetOwner()), Delay);
	}

	OnAppearanceChanged.Broadcast();
	return Applied;
}

void UWFireStateComponent::SetSimulationEnabled(bool bEnabled)
{
	const bool bChanged = bSimulationEnabled != bEnabled;
	bSimulationEnabled = bEnabled;
	SpreadElapsed = 0;
	SetComponentTickEnabled(bEnabled && !IsExtinguished() && !IsBurnedOut());
	if (bChanged)
	{
		// 미션의 정지·재개를 표현에도 전달한다. 표시 여부로 연소 판정을 정하지 않는다.
		OnAppearanceChanged.Broadcast();
	}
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
		UE_LOG(LogWFire, Log, TEXT("Fire BurnedOut Actor=%s"), *GetNameSafe(GetOwner()));
		OnAppearanceChanged.Broadcast();
		return;
	}

	WFirePropagation::TickSpread(GetOwner(), DeltaTime, SpreadElapsed, SpreadSettings, 0, this);
}

void UWFireStateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetSimulationEnabled(false);
	Super::EndPlay(EndPlayReason);
}
