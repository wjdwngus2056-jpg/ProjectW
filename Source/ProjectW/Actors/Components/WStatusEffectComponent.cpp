// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WStatusEffectComponent.h"
#include "WHealthComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY(LogWStatus);

UWStatusEffectComponent::UWStatusEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
	// 몸 전체의 초기 정의도 컴포넌트 내부의 편집 가능한 데이터다.
	auto* Body = CreateDefaultSubobject<UWStatusPart>(TEXT("BodyStatus"));
	Body->bWholeBody = true;
	Body->bCombustible = false;
	Parts.Add(Body);
}

UWStatusPart* UWStatusEffectComponent::Resolve(const UPrimitiveComponent* Surface) const
{
	if (!Surface || Surface->GetOwner() != GetOwner())
		return nullptr;
	UWStatusPart* Match = nullptr;
	UWStatusPart* Body = nullptr;
	for (UWStatusPart* Part : Parts)
	{
		if (!Part)
			continue;
		bool bMatches = Part->GetSurfacePrimitive() == Surface;
		for (const FComponentReference& Ref : Part->CollisionComponents)
			bMatches |= Ref.GetComponent(GetOwner()) == Surface;
		if (bMatches)
		{
			if (Match)
				return nullptr;
			Match = Part;
		}
		if (Part->bWholeBody && !Part->HasExplicitSurface() && Part->CollisionComponents.IsEmpty())
			Body = Part;
	}
	return Match ? Match : Parts.Num() == 1 ? Body : nullptr;
}

UWStatusPart* UWStatusEffectComponent::FindPart(FName Id) const
{
	for (UWStatusPart* Part : Parts)
		if (Part && Part->PartId == Id)
			return Part;
	return nullptr;
}

const FWStatusEffectDefinition* UWStatusEffectComponent::FindDefinition(FName Id) const
{
	return Definitions && Definitions->GetRowStruct() == FWStatusEffectDefinition::StaticStruct() ?
		Definitions->FindRow<FWStatusEffectDefinition>(Id, TEXT("Status"), false) : nullptr;
}

bool UWStatusEffectComponent::ApplyContact(const UPrimitiveComponent* Surface, const FGameplayTagContainer& Tags,
	float Amount, AActor* Source)
{
	UWStatusPart* Part = Resolve(Surface);
	return bSimulationEnabled && Part && Part->Accumulate(Tags, Amount, Source);
}

bool UWStatusEffectComponent::RefreshSlow(AActor* Source, FName EffectId, float Reduction, float Duration)
{
	// 출처/효과 ID 검증과 생존 판정은 공용 상태에서도 유지한다.
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	UWStatusPart* Body = FindPart(TEXT("Body"));
	if (!bSimulationEnabled || !IsValid(Source) || EffectId.IsNone() || !Health || !Health->CanReceiveSupport() || !Body ||
		!FMath::IsFinite(Reduction) || Reduction <= 0 || Reduction >= 1 || !FMath::IsFinite(Duration) || Duration <= 0 || Duration > 60)
		return false;
	return Body->RefreshStatus(TEXT("Slow"), Source, 1 - Reduction, Duration, EffectId);
}

float UWStatusEffectComponent::GetSpeedMultiplier() const
{
	if (!bSimulationEnabled)
		return 1;
	const auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>();
	if (Health && !Health->CanReceiveSupport())
		return 1;
	float Result = 1;
	for (const UWStatusPart* Part : Parts)
		if (Part)
			Result = FMath::Min(Result, Part->GetSpeedMultiplier());
	return Result;
}

void UWStatusEffectComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!Definitions)
		Definitions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Actors/Status/DT_StatusEffects.DT_StatusEffects"));
	TInlineComponentArray<UWStatusEffectComponent*> Owners(GetOwner());
	if (Owners.Num() != 1 || !Definitions)
	{
		UE_LOG(LogWStatus, Error, TEXT("Status owner/table invalid Actor=%s Owners=%d"), *GetNameSafe(GetOwner()), Owners.Num());
		SetSimulationEnabled(false);
		return;
	}
	TSet<FName> Seen;
	for (UWStatusPart* Part : Parts)
	{
		if (!Part || Part->PartId.IsNone() || Seen.Contains(Part->PartId) || Part->GetTypedOuter<UWStatusEffectComponent>() != this)
		{
			UE_LOG(LogWStatus, Error, TEXT("Status part invalid Actor=%s"), *GetNameSafe(GetOwner()));
			SetSimulationEnabled(false);
			return;
		}
		Seen.Add(Part->PartId);
		Part->Initialize();
	}
	if (auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>())
		Health->OnDied.AddUObject(this, &ThisClass::ClearTransient);
}

void UWStatusEffectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bSimulationEnabled || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0)
		return;
	bool bWork = false;
	for (UWStatusPart* Part : Parts)
		if (Part)
		{
			Part->Advance(DeltaTime);
			bWork |= Part->HasPendingWork();
		}
	SetComponentTickEnabled(bWork);
}

void UWStatusEffectComponent::RemoveSource(const AActor* Source)
{
	for (UWStatusPart* Part : Parts)
		if (Part)
			Part->RemoveSource(Source);
}

void UWStatusEffectComponent::ClearTransient()
{
	for (UWStatusPart* Part : Parts)
		if (Part)
			Part->ClearTransient();
}

void UWStatusEffectComponent::SetSimulationEnabled(bool bEnabled)
{
	bSimulationEnabled = bEnabled;
	if (!bEnabled)
		ClearTransient();
	for (UWStatusPart* Part : Parts)
		if (Part)
			Part->SetSimulationEnabled(bEnabled);
	SetComponentTickEnabled(bEnabled);
}

void UWStatusEffectComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	SetSimulationEnabled(false);
	if (auto* Health = GetOwner()->FindComponentByClass<UWHealthComponent>())
		Health->OnDied.RemoveAll(this);
	Super::EndPlay(Reason);
}
