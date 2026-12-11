// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WStatusPart.h"
#include "WStatusEffectComponent.h"
#include "WHealthComponent.h"
#include "Components/MeshComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"

UWStatusPart::UWStatusPart()
{
	RequiredSuppressionTag = WSkillElementTags::Water;
}

AActor* UWStatusPart::GetOwner() const
{
	const auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	return Status ? Status->GetOwner() : nullptr;
}

UWorld* UWStatusPart::GetWorld() const
{
	return GetOwner() ? GetOwner()->GetWorld() : nullptr;
}

bool UWStatusPart::HasBegunPlay() const
{
	const auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	return Status && Status->HasBegunPlay();
}

void UWStatusPart::Initialize()
{
	bSimulationEnabled = !HasExplicitSurface() || GetSurfacePrimitive();
	MaximumIntensity = FMath::IsFinite(MaximumIntensity) ? FMath::Max(1.0f, MaximumIntensity) : 100;
	MaximumBurnResistance = FMath::IsFinite(MaximumBurnResistance) ? FMath::Max(1.0f, MaximumBurnResistance) : 120;
	Intensity = 0;
	BurnResistance = MaximumBurnResistance;
	ReignitionRemaining = 0;
	SpreadElapsed = 0;
	States.Empty();
	if (!bSimulationEnabled)
		UE_LOG(LogWStatus, Error, TEXT("Status collision reference invalid Actor=%s Part=%s"), *GetNameSafe(GetOwner()), *PartId.ToString());
	if (bStartsBurning)
		TryIgnite();
}

bool UWStatusPart::HasExplicitSurface() const
{
	return !SurfaceComponent.ComponentProperty.IsNone() || !SurfaceComponent.PathToComponent.IsEmpty() ||
		SurfaceComponent.OverrideComponent.IsValid() || SurfaceComponent.OtherActor.IsValid();
}

UPrimitiveComponent* UWStatusPart::GetSurfacePrimitive() const
{
	auto* Surface = Cast<UPrimitiveComponent>(SurfaceComponent.GetComponent(GetOwner()));
	return IsValid(Surface) && Surface->GetOwner() == GetOwner() ? Surface : nullptr;
}

FBox UWStatusPart::GetSurfaceBounds() const
{
	if (const auto* Surface = GetSurfacePrimitive())
		return Surface->Bounds.GetBox();
	const FVector Origin = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	return FBox(Origin, Origin);
}

UWStatusPart* UWStatusPart::FindForSurface(const UPrimitiveComponent* Surface)
{
	auto* Status = IsValid(Surface) && Surface->GetOwner() ? Surface->GetOwner()->FindComponentByClass<UWStatusEffectComponent>() : nullptr;
	return Status ? Status->Resolve(Surface) : nullptr;
}

TArray<UMeshComponent*> UWStatusPart::GetPresentationMeshes() const
{
	TArray<UMeshComponent*> Result;
	for (const auto& Ref : PresentationMeshes)
		if (auto* Mesh = Cast<UMeshComponent>(Ref.GetComponent(GetOwner())); Mesh && Mesh->GetOwner() == GetOwner())
			Result.AddUnique(Mesh);
	if (Result.IsEmpty())
	{
		if (auto* Mesh = Cast<UMeshComponent>(GetSurfacePrimitive()))
			Result.Add(Mesh);
		else if (bWholeBody && GetOwner())
		{
			GetOwner()->GetComponents(Result);
			Result.RemoveAll([](const UMeshComponent* Mesh) { return Mesh->ComponentHasTag(TEXT("Fire.Ignore")); });
		}
	}
	return Result;
}

bool UWStatusPart::IsActive(FName Id) const
{
	return States.ContainsByPredicate([&](const FState& State) { return State.Id == Id && State.bActive; });
}

float UWStatusPart::GetProgress(FName Id) const
{
	float Value = 0;
	const auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	const auto* Def = Status ? Status->FindDefinition(Id) : nullptr;
	if (!Def)
		return 0;
	for (const auto& State : States)
		if (State.Id == Id)
			Value = FMath::Max(Value, State.bActive ? (Def->Effect == EWStatusEffect::Burning ? FMath::Clamp(Intensity / MaximumIntensity, 0.0f, 1.0f) : Def->Duration > 0 ? FMath::Clamp(State.Remaining / Def->Duration, 0.0f, 1.0f) : 1) : 0);
	return Value;
}

bool UWStatusPart::Accumulate(const FGameplayTagContainer& Tags, float Amount, AActor* Source)
{
	auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	const auto* Health = GetOwner() ? GetOwner()->FindComponentByClass<UWHealthComponent>() : nullptr;
	if (!Status || !Status->Definitions || !bSimulationEnabled || !Status->IsSimulationEnabled() || !HasBegunPlay() ||
		(Health && !Health->CanReceiveSupport()) || !FMath::IsFinite(Amount) || Amount <= 0)
		return false;
	Status->SetComponentTickEnabled(true);
	FGameplayTagContainer Target = Status->ActorTags;
	Target.AppendTags(TargetTags);
	bool bApplied = false;
	for (FName Id : Status->Definitions->GetRowNames())
	{
		const auto* Def = Status->FindDefinition(Id);
		if (!Def || !Def->IsValid() || Def->InputTags.IsEmpty() || !Tags.HasAll(Def->InputTags) || !Target.HasAll(Def->RequiredTargetTags) ||
			Target.HasAny(Def->BlockedTargetTags) || !FMath::IsFinite(Def->Threshold) || Def->Threshold <= 0 ||
			(Def->Effect == EWStatusEffect::Burning && (!bCombustible || !CanIgnite())))
			continue;
		float Scale = Def->InputScale;
		for (const auto& Resistance : Resistances)
			if (Tags.HasTag(Resistance.Key))
				Scale *= 1 - FMath::Clamp(Resistance.Value, 0.0f, 1.0f);
		for (const auto& Interaction : Def->Interactions)
			if (IsActive(Interaction.ActiveStatus))
				Scale *= FMath::Max(0.0f, Interaction.AccumulationMultiplier);
		if (!FMath::IsFinite(Scale) || Scale <= 0)
			continue;
		// 축적은 부위/상태가 공유하고 활성 이동 효과는 출처별로 보관한다.
		FState* State = States.FindByPredicate([&](const FState& Value) { return Value.Id == Id && !Value.bActive; });
		if (!State)
		{
			State = &States.AddDefaulted_GetRef();
			State->Id = Id;
		}
		State->Accumulation = FMath::Min(Def->Threshold, State->Accumulation + Amount * Scale);
		if (State->Accumulation >= Def->Threshold)
		{
			State->Accumulation = 0;
			bApplied |= RefreshStatus(Id, Source);
		}
		else
			bApplied = true;
	}
	return bApplied;
}

bool UWStatusPart::RefreshStatus(FName Id, AActor* Source, float Magnitude, float DurationOverride, FName StackKey)
{
	auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	const auto* Def = Status ? Status->FindDefinition(Id) : nullptr;
	if (!Def || !Def->IsValid() || !bSimulationEnabled || !Status->IsSimulationEnabled())
		return false;
	Status->SetComponentTickEnabled(true);
	FGameplayTagContainer Target = Status->ActorTags;
	Target.AppendTags(TargetTags);
	if (!Target.HasAll(Def->RequiredTargetTags) || Target.HasAny(Def->BlockedTargetTags))
		return false;
	FState* State = States.FindByPredicate([&](const FState& Value)
	{
		return Value.Id == Id && Value.bActive && (Def->Effect != EWStatusEffect::Movement || Value.Source == Source && Value.StackKey == StackKey);
	});
	const bool bStarting = State == nullptr;
	if (State && Def->Reapply == EWStatusReapply::Ignore)
		return false;
	if (Def->Effect == EWStatusEffect::Burning && !StartFire())
		return false;
	if (!State)
		State = &States.AddDefaulted_GetRef();
	State->Id = Id;
	State->Source = Source;
	State->StackKey = StackKey;
	State->bActive = true;
	const float Duration = DurationOverride > 0 ? DurationOverride : Def->Duration;
	State->Remaining = Def->Reapply == EWStatusReapply::Extend ? FMath::Min(Def->MaximumDuration, State->Remaining + Duration) : Duration;
	State->Multiplier = Magnitude >= 0 ? FMath::Clamp(Magnitude, 0.0f, 1.0f) : FMath::Clamp(Def->MovementMultiplier, 0.0f, 1.0f);
	Present(Id, bStarting, false);
	Status->OnStatusChanged.Broadcast(PartId, Id, true);
	UE_LOG(LogWStatus, Verbose, TEXT("Status active Actor=%s Part=%s Id=%s Remaining=%.2f"), *GetNameSafe(GetOwner()), *PartId.ToString(), *Id.ToString(), State->Remaining);
	return true;
}

bool UWStatusPart::CanIgnite() const
{
	return bCombustible && bSimulationEnabled && HasBegunPlay() && (!HasExplicitSurface() || GetSurfacePrimitive()) &&
		IsExtinguished() && !IsBurnedOut() && ReignitionRemaining <= 0;
}

float UWStatusPart::GetReignitionCooldownRemaining() const
{
	return ReignitionRemaining;
}

bool UWStatusPart::TryIgniteWithProbability(float Probability)
{
	if (!CanIgnite() || !FMath::IsFinite(Probability) || Probability <= 0 || Probability > 1 ||
		(Probability < 1 && FMath::FRand() >= Probability))
		return false;
	return TryIgnite();
}

bool UWStatusPart::TryApplySkillIgnition(const FGameplayTagContainer& SkillTags, const FWFireIgnitionChance& Chance)
{
	return SkillTags.HasTag(WSkillElementTags::Fire) && Chance.IsValid() && TryIgniteWithProbability(Chance.GetProbability());
}

bool UWStatusPart::TryIgnite()
{
	if (!CanIgnite())
		return false;
	Accumulate(FGameplayTagContainer(WSkillElementTags::Fire), 100, GetOwner());
	return !IsExtinguished();
}

bool UWStatusPart::StartFire()
{
	if (!CanIgnite())
		return false;
	Intensity = MaximumIntensity;
	SpreadElapsed = 0;
	OnAppearanceChanged.Broadcast();
	return true;
}

void UWStatusPart::StopFire(bool bProtection, float Extra)
{
	Intensity = 0;
	SpreadElapsed = 0;
	if (bProtection)
		ReignitionRemaining = FMath::Max(0.0f, ReignitionDelay) + FMath::Clamp(Extra, 0.0f, 60.0f);
	TArray<FName> Ended;
	auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	for (FState& State : States)
		if (const auto* Def = Status->FindDefinition(State.Id); Def && Def->Effect == EWStatusEffect::Burning)
		{
			State.bActive = false;
			State.Accumulation = 0;
			Ended.AddUnique(State.Id);
		}
	for (FName Id : Ended)
	{
		Present(Id, false, true);
		Status->OnStatusChanged.Broadcast(PartId, Id, false);
	}
	OnAppearanceChanged.Broadcast();
}

float UWStatusPart::TryApplySkillSuppression(const FGameplayTagContainer& SkillTags, float Amount, float ExtraReignitionDelay)
{
	if (!bSimulationEnabled || !RequiredSuppressionTag.IsValid() || !SkillTags.HasTag(RequiredSuppressionTag) || !FMath::IsFinite(Amount) || Amount <= 0)
		return 0;
	// 꺼진 목재와 불연 표면도 실제 물 접촉으로 젖는다. HP 피해와 무관하다.
	Accumulate(SkillTags, Amount);
	if (IsExtinguished() || IsBurnedOut())
		return 0;
	const float Applied = FMath::Min(Intensity, Amount);
	Intensity -= Applied;
	if (IsExtinguished())
		StopFire(true, ExtraReignitionDelay);
	else
		OnAppearanceChanged.Broadcast();
	return Applied;
}

float UWStatusPart::GetSpeedMultiplier() const
{
	float Value = 1;
	for (const auto& State : States)
		if (State.bActive && State.Remaining > 0)
			Value = FMath::Min(Value, State.Multiplier);
	return Value;
}

void UWStatusPart::Advance(float DeltaTime)
{
	if (!bSimulationEnabled)
		return;
	ReignitionRemaining = FMath::Max(0.0f, ReignitionRemaining - DeltaTime);
	auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	float PeriodDamage = 0;
	for (FState& State : States)
	{
		const auto* Def = Status->FindDefinition(State.Id);
		if (!Def)
			continue;
		State.Accumulation = FMath::Max(0.0f, State.Accumulation - FMath::Max(0.0f, Def->DecayPerSecond) * DeltaTime);
		if (!State.bActive)
			continue;
		if (Def->Duration > 0 || Def->Effect == EWStatusEffect::Movement)
		{
			State.Remaining -= DeltaTime;
			if (State.Remaining <= 0 || (Def->Effect == EWStatusEffect::Movement && !State.Source.IsValid()))
			{
				State.bActive = false;
				Present(State.Id, false, !IsActive(State.Id));
				Status->OnStatusChanged.Broadcast(PartId, State.Id, IsActive(State.Id));
				continue;
			}
		}
		if (Def->PeriodicDamage > 0 && Def->Period > 0)
		{
			State.PeriodElapsed += DeltaTime;
			if (State.PeriodElapsed >= Def->Period)
			{
				const int32 Steps = FMath::FloorToInt(State.PeriodElapsed / Def->Period);
				State.PeriodElapsed = FMath::Fmod(State.PeriodElapsed, Def->Period);
				PeriodDamage += Def->PeriodicDamage * Steps;
			}
		}
		Present(State.Id, false, false);
	}
	if (!IsExtinguished() && FMath::IsFinite(BurnResistanceLossPerSecond) && BurnResistanceLossPerSecond > 0)
	{
		BurnResistance = FMath::Max(0.0f, BurnResistance - BurnResistanceLossPerSecond * DeltaTime);
		if (IsBurnedOut())
			StopFire(false);
		else
			WFirePropagation::TickSpread(GetOwner(), DeltaTime, SpreadElapsed, SpreadSettings, 0, this);
	}
	if (PeriodDamage > 0)
		UGameplayStatics::ApplyDamage(GetOwner(), PeriodDamage, nullptr, nullptr, nullptr);
	// 종료된 기록은 축적을 남겨야 할 때만 보관하여 장시간 접촉의 배열 증가를 막는다.
	States.RemoveAll([](const FState& State) { return !State.bActive && State.Accumulation <= 0; });
}

void UWStatusPart::Present(FName Id, bool bStarting, bool bEnding)
{
	const auto* Status = GetTypedOuter<UWStatusEffectComponent>();
	const auto* Def = Status ? Status->FindDefinition(Id) : nullptr;
	if (!Def || !GetWorld())
		return;
	const auto Meshes = GetPresentationMeshes();
	const FVector Location = Meshes.IsEmpty() ? GetOwner()->GetActorLocation() : Meshes[0]->Bounds.Origin;
	const float Progress = bEnding ? 0 : GetProgress(Id);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (Def->PrimitiveDataIndex >= 3 && Def->PrimitiveDataIndex < 36)
			Mesh->SetCustomPrimitiveDataFloat(Def->PrimitiveDataIndex, Progress);
		if (Def->OverlayMaterial)
			{
				UMaterialInterface* Overlay = bEnding ? nullptr : Def->OverlayMaterial;
				if (bEnding)
					for (const auto& Other : States)
						if (Other.bActive)
							if (const auto* OtherDef = Status->FindDefinition(Other.Id); OtherDef && OtherDef->OverlayMaterial)
								Overlay = OtherDef->OverlayMaterial;
				Mesh->SetOverlayMaterial(Overlay);
			}
	}
	if (bStarting || bEnding)
	{
		if (UNiagaraSystem* Effect = bStarting ? Def->StartEffect : Def->EndEffect)
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effect, Location);
		if (USoundBase* Sound = bStarting ? Def->StartSound : Def->EndSound)
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, Location);
	}
	if (bStarting && !Loops.Contains(Id) && Def->LoopEffect && !Meshes.IsEmpty())
		Loops.Add(Id, UNiagaraFunctionLibrary::SpawnSystemAttached(Def->LoopEffect, Meshes[0], NAME_None, FVector::ZeroVector,
			FRotator::ZeroRotator, EAttachLocation::SnapToTarget, false));
	if (bStarting && !Sounds.Contains(Id) && Def->LoopSound && !Meshes.IsEmpty())
		Sounds.Add(Id, UGameplayStatics::SpawnSoundAttached(Def->LoopSound, Meshes[0]));
	if (auto* Loop = Loops.Find(Id); Loop && *Loop)
	{
		(*Loop)->SetVariableFloat(TEXT("User.StatusProgress"), Progress);
		if (bEnding)
		{
			(*Loop)->DestroyComponent();
			Loops.Remove(Id);
		}
	}
	if (auto* Sound = Sounds.Find(Id); bEnding && Sound && *Sound)
	{
		(*Sound)->Stop();
		(*Sound)->DestroyComponent();
		Sounds.Remove(Id);
	}
}

void UWStatusPart::ClearTransient()
{
	for (auto& State : States)
	{
		const auto* Def = GetTypedOuter<UWStatusEffectComponent>()->FindDefinition(State.Id);
		if (Def && Def->Effect == EWStatusEffect::Burning)
			continue;
		State.bActive = false;
		State.Accumulation = 0;
		Present(State.Id, false, true);
	}
	States.RemoveAll([](const FState& State) { return !State.bActive; });
}

void UWStatusPart::RemoveSource(const AActor* Source)
{
	for (auto& State : States)
		if (const auto* Def = GetTypedOuter<UWStatusEffectComponent>()->FindDefinition(State.Id);
			Def && Def->Effect == EWStatusEffect::Movement && State.Source == Source)
		{
			State.bActive = false;
			State.Accumulation = 0;
			Present(State.Id, false, !IsActive(State.Id));
		}
}

void UWStatusPart::SetSimulationEnabled(bool bEnabled)
{
	bSimulationEnabled = bEnabled;
	SpreadElapsed = 0;
	// 미션 연출/결과 중에는 유지 연출도 같은 시뮬레이션 수명을 따른다.
	for (const auto& Loop : Loops)
		if (Loop.Value)
			Loop.Value->SetPaused(!bEnabled);
	for (const auto& Sound : Sounds)
		if (Sound.Value)
			Sound.Value->SetPaused(!bEnabled);
	// 동적 장판/Actor 제거와 맵 종료에서는 외부 수명 오디오도 명시적으로 끝낸다.
	if (!bEnabled && GetOwner() && (GetOwner()->IsActorBeingDestroyed() || (GetWorld() && GetWorld()->bIsTearingDown)))
	{
		for (const auto& Loop : Loops)
			if (Loop.Value)
				Loop.Value->DestroyComponent();
		for (const auto& Sound : Sounds)
			if (Sound.Value)
			{
				Sound.Value->Stop();
				Sound.Value->DestroyComponent();
			}
		Loops.Empty();
		Sounds.Empty();
	}
	OnAppearanceChanged.Broadcast();
}
