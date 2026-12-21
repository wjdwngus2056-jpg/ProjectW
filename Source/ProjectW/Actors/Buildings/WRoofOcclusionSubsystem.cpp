// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRoofOcclusionSubsystem.h"

#include "WCameraOcclusionMaterials.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "SceneView.h"

const FName UWRoofOcclusionSubsystem::SurfaceEffectTag(TEXT("Roof.SurfaceEffect"));

namespace
{
	constexpr double CircleRadius = 0.255;

	void SetCircleData(UPrimitiveComponent& Primitive, const FVector4& Circle, float Strength, double ViewHeight)
	{
		Primitive.SetCustomPrimitiveDataVector4(UWRoofOcclusionSubsystem::CircleDataIndex, Circle);
		Primitive.SetCustomPrimitiveDataFloat(UWRoofOcclusionSubsystem::CircleStrengthIndex, Strength);
		Primitive.SetCustomPrimitiveDataFloat(UWRoofOcclusionSubsystem::CircleViewHeightIndex, ViewHeight);
	}

	// 일반 메시도 액터 설정 없이 공용 재질에 원본의 텍스처와 색상 파라미터를 전달한다.
	void CopySurfaceAppearance(UMaterialInstanceDynamic& Target, UMaterialInterface& Source)
	{
		const auto CopyTexture = [&Target, &Source](FName Parameter, TConstArrayView<FName> Names)
		{
			for (FName Name : Names)
			{
				UTexture* Texture = nullptr;
				if (Source.GetTextureParameterValue(FMaterialParameterInfo(Name), Texture) && Texture)
				{
					Target.SetTextureParameterValue(Parameter, Texture);
					return;
				}
			}
		};
		const FName BaseColorNames[] = {TEXT("BaseColorTexture"), TEXT("BaseColor"), TEXT("Albedo"), TEXT("DiffuseTexture")};
		const FName NormalNames[] = {TEXT("NormalTexture"), TEXT("NormalMap"), TEXT("Normal")};
		const FName RoughnessNames[] = {TEXT("RoughnessTexture"), TEXT("RoughnessMap")};
		const FName MetallicNames[] = {TEXT("MetallicTexture"), TEXT("MetallicMap")};
		CopyTexture(BaseColorNames[0], BaseColorNames);
		CopyTexture(NormalNames[0], NormalNames);
		CopyTexture(RoughnessNames[0], RoughnessNames);
		CopyTexture(MetallicNames[0], MetallicNames);
		for (const FName Name : {FName(TEXT("BaseColor")), FName(TEXT("Color")), FName(TEXT("Tint"))})
		{
			FLinearColor Color;
			if (Source.GetVectorParameterValue(FMaterialParameterInfo(Name), Color))
			{
				Target.SetVectorParameterValue(TEXT("CameraOcclusionTint"), Color);
				break;
			}
		}
	}
}

void UWRoofOcclusionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadedSurfaceMaterials = SurfaceMaterials.LoadSynchronous();
	LoadedDefaultMasked = DefaultMaskedMaterial.LoadSynchronous();
	LoadedDefaultTranslucent = DefaultTranslucentMaterial.LoadSynchronous();
}

void UWRoofOcclusionSubsystem::Deinitialize()
{
	ResetView();
	Super::Deinitialize();
}

void UWRoofOcclusionSubsystem::ResetView()
{
	for (auto& Pair : OccludedSurfaces)
	{
		RestoreSurface(Pair.Key.Get(), Pair.Value);
	}
	OccludedSurfaces.Reset();
	for (const auto& Effect : DimmedEffects)
	{
		if (UNiagaraComponent* Niagara = Effect.Get())
		{
			Niagara->SetCustomPrimitiveDataFloat(CircleStrengthIndex, 0);
		}
	}
	DimmedEffects.Reset();
	PreviousPawn.Reset();
	CircleViewRect = FIntRect();
}

void UWRoofOcclusionSubsystem::StartSurface(UStaticMeshComponent& Mesh, FOccludedSurface& Surface) const
{
	// 원본 메시의 그림자와 충돌은 유지하고, 카메라에서 보이는 원 안만 별도의 레이어로 그린다.
	auto* Film = NewObject<UStaticMeshComponent>(Mesh.GetOwner(), NAME_None, RF_Transient);
	Film->SetupAttachment(&Mesh);
	Film->SetMobility(EComponentMobility::Movable);
	Film->SetStaticMesh(Mesh.GetStaticMesh());
	Film->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Film->SetGenerateOverlapEvents(false);
	Film->SetCanEverAffectNavigation(false);
	Film->SetCastShadow(false);
	Film->SetVisibleInRayTracing(false);
	Film->SetAffectDynamicIndirectLighting(false);
	Film->SetAffectDistanceFieldLighting(false);
	Film->SetVisibility(false);

	for (int32 Index = 0; Index < Mesh.GetNumMaterials(); ++Index)
	{
		UMaterialInterface* Source = Mesh.GetMaterial(Index);
		const auto* Style = LoadedSurfaceMaterials ? LoadedSurfaceMaterials->Materials.Find(Source) : nullptr;
		UMaterialInterface* Masked = LoadedDefaultMasked;
		UMaterialInterface* Translucent = LoadedDefaultTranslucent;
		if (Style && Style->Masked && Style->Translucent)
		{
			Masked = Style->Masked;
			Translucent = Style->Translucent;
		}
		else if (Source)
		{
			auto* MaskedInstance = UMaterialInstanceDynamic::Create(Masked, &Mesh);
			auto* TranslucentInstance = UMaterialInstanceDynamic::Create(Translucent, Film);
			CopySurfaceAppearance(*MaskedInstance, *Source);
			CopySurfaceAppearance(*TranslucentInstance, *Source);
			Masked = MaskedInstance;
			Translucent = TranslucentInstance;
		}

		Surface.OriginalOverrides.Emplace(Mesh.OverrideMaterials.IsValidIndex(Index) ? Mesh.OverrideMaterials[Index].Get() : nullptr);
		Surface.AppliedMaterials.Add(Masked);
		if (Source != Masked)
		{
			Mesh.SetMaterial(Index, Masked);
		}
		Film->SetMaterial(Index, Translucent);
	}
	Film->RegisterComponent();
	Surface.Film = Film;
}

void UWRoofOcclusionSubsystem::RestoreSurface(UStaticMeshComponent* Mesh, FOccludedSurface& Surface) const
{
	if (Mesh)
	{
		Mesh->SetCustomPrimitiveDataFloat(CircleStrengthIndex, 0);
		for (int32 Index = 0; Index < Surface.OriginalOverrides.Num(); ++Index)
		{
			// 연출 도중 다른 시스템이 재질을 교체했다면 새 재질을 보존한다.
			if (Mesh->GetMaterial(Index) == Surface.AppliedMaterials[Index].Get())
			{
				Mesh->SetMaterial(Index, Surface.OriginalOverrides[Index].Get());
			}
		}
	}
	if (UStaticMeshComponent* Film = Surface.Film.Get())
	{
		Film->DestroyComponent();
	}
}

void UWRoofOcclusionSubsystem::UpdateSurfaces(const TSet<UStaticMeshComponent*>& Requested, const FVector4& ViewCircle,
	const FVector& PlayerLocation, float DeltaSeconds)
{
	for (UStaticMeshComponent* Mesh : Requested)
	{
		if (!OccludedSurfaces.Contains(Mesh))
		{
			StartSurface(*Mesh, OccludedSurfaces.Add(Mesh));
		}
	}

	TMap<AActor*, float> EffectOwners;
	const FVector4 Circle(ViewCircle.X, ViewCircle.Y, ViewCircle.Z, CircleRadius);
	for (auto It = OccludedSurfaces.CreateIterator(); It; ++It)
	{
		UStaticMeshComponent* Mesh = It.Key().Get();
		FOccludedSurface& Surface = It.Value();
		UStaticMeshComponent* Film = Surface.Film.Get();
		const bool bRequested = Mesh && Requested.Contains(Mesh);
		if (bRequested)
		{
			Surface.CloseDelay = 0.20f;
			Surface.Openness = FMath::Min(1.0f, Surface.Openness + DeltaSeconds / 0.15f);
		}
		else
		{
			const float Waiting = FMath::Min(Surface.CloseDelay, DeltaSeconds);
			Surface.CloseDelay -= Waiting;
			Surface.Openness = FMath::Max(0.0f, Surface.Openness - (DeltaSeconds - Waiting) / 0.30f);
		}

		if (!Mesh || !Film || Surface.Openness <= 0)
		{
			RestoreSurface(Mesh, Surface);
			It.RemoveCurrent();
			continue;
		}

		Surface.Circle = Circle;
		Surface.CircleStrength = ViewCircle.Z > 0 ? FMath::SmoothStep(0.0f, 1.0f, Surface.Openness) : 0;
		SetCircleData(*Mesh, Circle, Surface.CircleStrength, ViewCircle.W);
		SetCircleData(*Film, Circle, Surface.CircleStrength, ViewCircle.W);
		const auto& Data = Mesh->GetCustomPrimitiveData().Data;
		Film->SetCustomPrimitiveDataFloatArray(0, MakeArrayView(Data.GetData(), FMath::Min(Data.Num(), SurfaceDataCount)));
		Film->SetVisibility(Surface.CircleStrength > 0);
		float& EffectStrength = EffectOwners.FindOrAdd(Mesh->GetOwner());
		EffectStrength = FMath::Max(EffectStrength, Surface.CircleStrength);
	}

	// 화재 투명도는 카메라 표시 전용이다. 발광하는 조명과 실제 연소 상태는 기존 시스템이 관리한다.
	TSet<TWeakObjectPtr<UNiagaraComponent>> ActiveEffects;
	for (const auto& Pair : EffectOwners)
	{
		TInlineComponentArray<UNiagaraComponent*> Effects(Pair.Key);
		for (UNiagaraComponent* Effect : Effects)
		{
			if (Effect->ComponentHasTag(SurfaceEffectTag) &&
				FVector::DistSquared(PlayerLocation, Effect->GetComponentLocation()) < FMath::Square(850.0))
			{
				SetCircleData(*Effect, Circle, Pair.Value, ViewCircle.W);
				ActiveEffects.Add(Effect);
			}
		}
	}
	for (const auto& Previous : DimmedEffects)
	{
		if (UNiagaraComponent* Effect = Previous.Get(); Effect && !ActiveEffects.Contains(Previous))
		{
			Effect->SetCustomPrimitiveDataFloat(CircleStrengthIndex, 0);
		}
	}
	DimmedEffects = MoveTemp(ActiveEffects);
}

FVector4 UWRoofOcclusionSubsystem::UpdateCircleProjection(const APawn& Pawn, const FVector& Target)
{
	const auto* Controller = Cast<APlayerController>(Pawn.GetController());
	const ULocalPlayer* Local = Controller ? Controller->GetLocalPlayer() : nullptr;
	FSceneViewProjectionData Projection;
	if (!Local || !Local->ViewportClient || !Local->GetProjectionData(Local->ViewportClient->Viewport, Projection))
	{
		CircleViewRect = FIntRect();
		return FVector4(0, 0, 0, 0);
	}

	CircleViewRect = Projection.GetConstrainedViewRect();
	CircleViewProjection = Projection.ComputeViewProjectionMatrix();
	FVector2D Screen;
	if (CircleViewRect.Width() <= 0 || CircleViewRect.Height() <= 0 ||
		!FSceneView::ProjectWorldToScreen(Target, CircleViewRect, CircleViewProjection, Screen))
	{
		return FVector4(0, 0, 0, 0);
	}
	return FVector4((Screen.X - CircleViewRect.Min.X) / CircleViewRect.Width(),
		(Screen.Y - CircleViewRect.Min.Y) / CircleViewRect.Height(),
		static_cast<double>(CircleViewRect.Width()) / CircleViewRect.Height(), CircleViewRect.Height());
}

bool UWRoofOcclusionSubsystem::IsCircleAimPassable(const FOccludedSurface& Surface, const FVector& HitPoint) const
{
	const FVector4& Circle = Surface.Circle;
	FVector2D Screen;
	if (Surface.CircleStrength <= 0 || CircleViewRect.Width() <= 0 || CircleViewRect.Height() <= 0 ||
		!FSceneView::ProjectWorldToScreen(HitPoint, CircleViewRect, CircleViewProjection, Screen))
	{
		return false;
	}

	const FVector2D Offset(((Screen.X - CircleViewRect.Min.X) / CircleViewRect.Width() - Circle.X) * Circle.Z,
		(Screen.Y - CircleViewRect.Min.Y) / CircleViewRect.Height() - Circle.Y);
	// 디더의 점 하나마다 조준 대상이 바뀌지 않도록 원 안의 평균 투과 범위를 사용한다.
	const double Distance = Offset.Size() / Circle.W;
	const double Fade = Surface.CircleStrength * (1 - FMath::SmoothStep(0.65, 1.0, Distance));
	const double Coverage = Surface.CircleStrength * (1 - FMath::SmoothStep(0.82, 1.0, Distance));
	return Fade * Coverage >= 0.52;
}

bool UWRoofOcclusionSubsystem::CanOccludeCamera(const UPrimitiveComponent* Component) const
{
	const auto* Mesh = Cast<UStaticMeshComponent>(Component);
	const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
	return LoadedDefaultMasked && LoadedDefaultTranslucent && Owner && !Owner->IsHidden() && !Owner->IsA<APawn>() &&
		Mesh->GetStaticMesh() && Mesh->GetNumMaterials() > 0 && Mesh->bRenderInMainPass && Mesh->IsVisible() &&
		!Mesh->IsA<UInstancedStaticMeshComponent>();
}

void UWRoofOcclusionSubsystem::UpdateView(APawn* Pawn, const APlayerCameraManager& Camera, float DeltaSeconds)
{
	if (!IsValid(Pawn) || Camera.GetViewTarget() != Pawn)
	{
		if (PreviousPawn.IsValid() || !OccludedSurfaces.IsEmpty())
		{
			ResetView();
		}
		return;
	}

	TRACE_CPUPROFILER_EVENT_SCOPE(WRoofOcclusion_UpdateView);
	const FVector Body = Pawn->GetActorLocation();
	const FVector Eye = Pawn->GetPawnViewLocation();
	const FVector CameraLocation = Camera.GetCameraLocation();
	if (Camera.bGameCameraCutThisFrame || PreviousPawn.Get() != Pawn ||
		FVector::DistSquared(PreviousPawnLocation, Body) > FMath::Square(350.0) ||
		FVector::DistSquared(PreviousCameraLocation, CameraLocation) > FMath::Square(600.0))
	{
		ResetView();
	}
	PreviousPawn = Pawn;
	PreviousPawnLocation = Body;
	PreviousCameraLocation = CameraLocation;
	const FVector4 ViewCircle = UpdateCircleProjection(*Pawn, Body);

	TSet<UStaticMeshComponent*> Requested;
	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RoofOcclusion), true, Pawn);
	const FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllObjects);
	const auto Collect = [&](const FVector& End, double MinimumZ)
	{
		GetWorld()->LineTraceMultiByObjectType(Hits, CameraLocation, End, Objects, Params);
		for (const FHitResult& Hit : Hits)
		{
			if (Hit.ImpactPoint.Z >= MinimumZ && CanOccludeCamera(Hit.GetComponent()))
			{
				Requested.Add(CastChecked<UStaticMeshComponent>(Hit.GetComponent()));
			}
		}
	};

	if (ViewCircle.Z > 0)
	{
		// 머리·몸통·어깨를 가리는 부재가 있을 때만 주변 부재까지 확인한다.
		const FVector Shoulder = Camera.GetCameraRotation().Quaternion().GetRightVector() * 22;
		for (const FVector& Point : {Eye, Body, Body + Shoulder, Body - Shoulder})
		{
			Collect(Point, Body.Z - 25);
		}
		if (!Requested.IsEmpty())
		{
			// 캐릭터 앞의 깊이까지만 샘플링해 이웃한 벽·기와가 같은 원으로 이어지게 한다.
			const FVector Forward = Camera.GetCameraRotation().Vector();
			const FMatrix Inverse = CircleViewProjection.InverseFast();
			const FVector2D Center(CircleViewRect.Min.X + ViewCircle.X * CircleViewRect.Width(),
				CircleViewRect.Min.Y + ViewCircle.Y * CircleViewRect.Height());
			const double Depth = FVector::DotProduct(Body - CameraLocation, Forward) - 35;
			for (const double Ring : {0.48, 0.86})
			{
				for (int32 Sample = 0; Sample < 8; ++Sample)
				{
					const double Angle = (Sample + Ring) * UE_TWO_PI / 8;
					const FVector2D Point = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (ViewCircle.W * CircleRadius * Ring);
					FVector Origin, Direction;
					FSceneView::DeprojectScreenToWorld(Point, CircleViewRect, Inverse, Origin, Direction);
					const double ForwardAmount = FVector::DotProduct(Direction, Forward);
					if (Depth > 0 && ForwardAmount > UE_SMALL_NUMBER)
					{
						Collect(CameraLocation + Direction * (Depth / ForwardAmount), Body.Z - 25);
					}
				}
			}
		}
	}
	UpdateSurfaces(Requested, ViewCircle, Body, DeltaSeconds);
}

bool UWRoofOcclusionSubsystem::TraceCursorSurface(const APawn& Pawn, const FVector& Start, const FVector& End, FHitResult& OutHit) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CursorSurfaceAim), false, &Pawn);
	while (GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params))
	{
		const auto* Mesh = Cast<UStaticMeshComponent>(OutHit.GetComponent());
		const auto* Surface = OccludedSurfaces.Find(Mesh);
		if (!Surface || !IsCircleAimPassable(*Surface, OutHit.ImpactPoint))
		{
			return true;
		}
		// 같은 Actor의 뒤쪽 바닥이나 벽에 커서가 닿도록 원 안의 부재 하나만 건너뛴다.
		Params.AddIgnoredComponent(Mesh);
	}
	return false;
}
