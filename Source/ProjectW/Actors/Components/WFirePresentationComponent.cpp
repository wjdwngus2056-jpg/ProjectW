// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFirePresentationComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "ProjectW/Actors/Buildings/WRoofOcclusionSubsystem.h"
#include "WStatusPart.h"
#include "WStatusEffectComponent.h"

const FName UWFirePresentationComponent::SurfaceMeshTag(TEXT("Fire.Surface"));
const FName UWFirePresentationComponent::IgnoredMeshTag(TEXT("Fire.Ignore"));
const FName UWFirePresentationComponent::FlameComponentTag(TEXT("Fire.Flame"));

UWFirePresentationComponent::UWFirePresentationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UWFirePresentationComponent::BeginPlay()
{
	Super::BeginPlay();
	auto* Status = GetOwner()->FindComponentByClass<UWStatusEffectComponent>();
	FireState = Status ? Status->FindPart(PartId) : nullptr;
	if (!FireState)
	{
		UE_LOG(LogWStatus, Warning, TEXT("Fire presentation needs FireState Actor=%s"), *GetNameSafe(GetOwner()));
		return;
	}
	if (BurnAmountDataIndex == SurfaceHeatDataIndex || BurnAmountDataIndex == PatternSeedDataIndex ||
		SurfaceHeatDataIndex == PatternSeedDataIndex)
	{
		UE_LOG(LogWStatus, Warning, TEXT("Fire presentation needs distinct CPD indices Actor=%s"), *GetNameSafe(GetOwner()));
		return;
	}

	// 명시적 부위는 해당 메시만 갱신한다. 같은 건물의 다른 기둥/벽에 그을림을 쓰지 않는다.
	TArray<UMeshComponent*> Meshes;
	if (FireState->HasExplicitSurface())
	{
		if (auto* Mesh = Cast<UMeshComponent>(FireState->GetSurfacePrimitive()))
			Meshes.Add(Mesh);
	}
	else
	{
		GetOwner()->GetComponents(Meshes);
		const bool bHasTaggedSurface = Meshes.ContainsByPredicate([](const UMeshComponent* Mesh)
		{
			return Mesh->ComponentHasTag(SurfaceMeshTag) && !Mesh->ComponentHasTag(IgnoredMeshTag);
		});
		Meshes.RemoveAll([bHasTaggedSurface](const UMeshComponent* Mesh)
		{
			return Mesh->ComponentHasTag(IgnoredMeshTag) || (bHasTaggedSurface && !Mesh->ComponentHasTag(SurfaceMeshTag));
		});
	}
	for (UMeshComponent* Mesh : Meshes)
	{
		SurfaceMeshes.Add(Mesh);
		const float Seed = static_cast<float>(HashCombine(GetTypeHash(GetOwner()->GetFName()), GetTypeHash(Mesh->GetFName())) & 65535) / 65535.0f;
		Mesh->SetCustomPrimitiveDataFloat(FMath::Clamp(PatternSeedDataIndex, 0, 35), Seed);
	}

	TArray<UNiagaraComponent*> Effects;
	GetOwner()->GetComponents(Effects);
	for (UNiagaraComponent* Effect : Effects)
	{
		if (!FireState->HasExplicitSurface() && Effect->ComponentHasTag(FlameComponentTag))
		{
			FlameEffect = Effect;
			break;
		}
	}
	if (!FlameEffect && FlameSystem && GetOwner()->GetRootComponent())
	{
		// 임의 Actor에서도 기존 이펙트를 가져가지 않고 자신이 만든 루프만 정리한다.
		FlameEffect = NewObject<UNiagaraComponent>(GetOwner(), NAME_None, RF_Transient);
		FlameEffect->SetAutoActivate(false);
		// 부위별 루프를 메시 아래에 두어 지붕 가림이 해당 루프의 렌더링에만 전달되게 한다.
		UMeshComponent* Surface = FireState->HasExplicitSurface() && !SurfaceMeshes.IsEmpty() ? SurfaceMeshes[0].Get() : nullptr;
		FlameEffect->SetupAttachment(Surface ? static_cast<USceneComponent*>(Surface) : GetOwner()->GetRootComponent());
		FlameEffect->RegisterComponent();
		bOwnsFlameEffect = true;
	}
	if (FlameEffect)
	{
		// 에디터에 배치한 화염 루프도 생성한 루프와 같은 화면 가림 값을 받는다.
		FlameEffect->ComponentTags.AddUnique(UWRoofOcclusionSubsystem::SurfaceEffectTag);
		if (FlameSystem)
		{
			FlameEffect->SetAsset(FlameSystem);
		}
		FlameEffect->SetAbsolute(true, true, true);
		FlameEffect->SetCastShadow(false);
	}

	const float Interval = FMath::IsFinite(UpdateInterval) ? FMath::Clamp(UpdateInterval, 0.05f, 1.0f) : 0.1f;
	SetComponentTickInterval(Interval);
	AddTickPrerequisiteComponent(Status);
	FireState->OnAppearanceChanged.AddUObject(this, &ThisClass::UpdatePresentation);
	UpdatePresentation();
}

bool UWFirePresentationComponent::HasFlameSystem() const
{
	return FlameEffect && FlameEffect->GetAsset();
}

void UWFirePresentationComponent::UpdateFlamePlacement()
{
	FBox Bounds(ForceInit);
	for (const TWeakObjectPtr<UMeshComponent>& WeakMesh : SurfaceMeshes)
	{
		if (const UMeshComponent* Mesh = WeakMesh.Get())
		{
			Bounds += Mesh->Bounds.GetBox();
		}
	}
	if (!Bounds.IsValid)
	{
		Bounds = FBox(GetOwner()->GetActorLocation() - FVector(50), GetOwner()->GetActorLocation() + FVector(50));
	}
	const float Strength = FMath::Clamp(FireState->GetIntensity() / FireState->MaximumIntensity, 0.0f, 1.0f);
	if (LastFlameBounds.IsValid && Bounds.Equals(LastFlameBounds, 0.1) && FMath::IsNearlyEqual(Strength, LastFlameStrength))
	{
		return;
	}
	LastFlameBounds = Bounds;
	LastFlameStrength = Strength;

	// 바닥부터 몸체의 절반까지 불꽃의 뿌리를 분산한다. 지붕 위에만 뜨는 표현을 피한다.
	const FVector Size = Bounds.GetSize();
	const float Offset = FMath::IsFinite(SurfaceHeightOffset) ? SurfaceHeightOffset : 0;
	FlameEffect->SetWorldLocation(FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y,
		Bounds.Min.Z + Size.Z * 0.25 + 3 + Offset));
	FlameEffect->SetWorldRotation(FRotator::ZeroRotator);
	FlameEffect->SetWorldScale3D(FVector::OneVector);
	FlameEffect->SetVariableVec3(TEXT("User.FireExtent"), FVector(FMath::Max(Size.X * 0.85, 12.0),
		FMath::Max(Size.Y * 0.85, 12.0), FMath::Max(Size.Z * 0.5, 2.0)));
	const float Multiplier = FMath::IsFinite(FlameSizeMultiplier) ? FMath::Clamp(FlameSizeMultiplier, 0.1f, 4.0f) : 1;
	const double Area = FMath::Max(Size.X * Size.Y, 1.0);
	const double CoverageWidth = FMath::Max3(75.0, FMath::Sqrt(Area / 16), FMath::Max(Size.X, Size.Y) / 10);
	const double Height = FMath::Max3(135.0, Size.Z * 0.8, CoverageWidth * 1.8);
	const double Width = FMath::Max(CoverageWidth, Height * 0.4);
	const float SizeStrength = FMath::Lerp(0.75f, 1.0f, Strength);
	FlameEffect->SetVariableVec2(TEXT("User.FlameSize"), FVector2D(Width, Height) * Multiplier * SizeStrength);
	FlameEffect->SetVariableVec2(TEXT("User.SmokeSize"), FVector2D(Width * 1.2, Height * 0.7) * Multiplier);
	FlameEffect->SetVariableFloat(TEXT("User.FireIntensity"), Strength);
	// 대상마다 시스템 하나를 유지한다. 큰 표면은 폭과 밀도를 함께 늘리되 발생량은 상한을 둔다.
	const float CoverageRate = FMath::Clamp(static_cast<float>(Area / (Width * Width) * 2), 12.0f, 32.0f);
	FlameEffect->SetVariableFloat(TEXT("User.FlameSpawnRate"), CoverageRate * FMath::Sqrt(Strength));
	FlameEffect->SetVariableFloat(TEXT("User.SmokeSpawnRate"), 4 * Strength);
	FlameEffect->SetVariableFloat(TEXT("User.EmberSpawnRate"), 3 * Strength);
	// 크기·개수와 알파를 모두 선형 감소시키면 약한 불이 보이지 않으므로 실루엣의 불투명도는 유지한다.
	FlameEffect->SetVariableLinearColor(TEXT("User.FireColor"), FLinearColor(1, 1, 1, 1));
	FlameEffect->SetVariableLinearColor(TEXT("User.SmokeColor"), FLinearColor(1, 1, 1, Strength));
	// 바운드는 표시 영역만 제어하며 가연성 충돌·확산 반경을 바꾸지 않는다.
	const double Margin = FMath::Max(Width, Height) * Multiplier + 200;
	FlameEffect->SetSystemFixedBounds(FBox(FVector(-Size.X * 0.5 - Margin, -Size.Y * 0.5 - Margin, -Size.Z * 0.25 - 50),
		FVector(Size.X * 0.5 + Margin, Size.Y * 0.5 + Margin, Size.Z * 0.25 + Margin + 250)));
}

void UWFirePresentationComponent::UpdatePresentation()
{
	if (!FireState || !FireState->HasBegunPlay())
	{
		SetComponentTickEnabled(FireState != nullptr);
		return;
	}

	const bool bBurning = !FireState->IsExtinguished() && !FireState->IsBurnedOut();
	if (bBurning)
	{
		SurfaceHeat = FMath::Lerp(0.4f, 1.0f, FMath::Clamp(FireState->GetIntensity() / FireState->MaximumIntensity, 0.0f, 1.0f));
	}
	if (!FMath::IsNearlyEqual(SurfaceHeat, LastSurfaceHeat, 0.0001f))
	{
		for (const TWeakObjectPtr<UMeshComponent>& WeakMesh : SurfaceMeshes)
		{
			if (UMeshComponent* Mesh = WeakMesh.Get())
			{
				Mesh->SetCustomPrimitiveDataFloat(FMath::Clamp(SurfaceHeatDataIndex, 0, 35), SurfaceHeat);
			}
		}
		LastSurfaceHeat = SurfaceHeat;
	}
	const float BurnAmount = FireState->GetBurnFraction();
	if (!FMath::IsNearlyEqual(LastBurnAmount, BurnAmount, 0.0001f))
	{
		for (const TWeakObjectPtr<UMeshComponent>& WeakMesh : SurfaceMeshes)
		{
			if (UMeshComponent* Mesh = WeakMesh.Get())
			{
				Mesh->SetCustomPrimitiveDataFloat(FMath::Clamp(BurnAmountDataIndex, 0, 35), BurnAmount);
			}
		}
		LastBurnAmount = BurnAmount;
	}

	if (HasFlameSystem())
	{
		if (bBurning)
		{
			UpdateFlamePlacement();
			if (!bLoopRequested)
			{
				FlameEffect->Activate(true);
			}
			FlameEffect->SetPaused(!FireState->IsSimulationEnabled());
		}
		else if (bLoopRequested)
		{
			// 진압 직후 새 입자를 끊고 이미 생긴 짧은 불꽃·연기는 자연스럽게 소멸시킨다.
			FlameEffect->SetPaused(false);
			FlameEffect->Deactivate();
		}
	}
	bLoopRequested = bBurning && HasFlameSystem();
	SetComponentTickEnabled((bBurning || SurfaceHeat > 0) && FireState->IsSimulationEnabled());
}

void UWFirePresentationComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (FireState && FireState->IsSimulationEnabled() && FireState->IsExtinguished())
	{
		// 진압 직후 검은 흔적은 유지하고 잔열만 식힌다. 미션 정지 중에는 냉각 시간도 흐르지 않는다.
		const float Duration = FMath::IsFinite(EmberCoolingDuration) ? FMath::Max(0.1f, EmberCoolingDuration) : 2.5f;
		SurfaceHeat = FMath::Max(0.0f, SurfaceHeat - DeltaTime / Duration);
	}
	UpdatePresentation();
}

void UWFirePresentationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetComponentTickEnabled(false);
	if (FireState)
	{
		FireState->OnAppearanceChanged.RemoveAll(this);
	}
	if (FlameEffect)
	{
		FlameEffect->DeactivateImmediate();
		if (bOwnsFlameEffect)
		{
			FlameEffect->DestroyComponent();
		}
	}
	SurfaceMeshes.Reset();
	Super::EndPlay(EndPlayReason);
}
