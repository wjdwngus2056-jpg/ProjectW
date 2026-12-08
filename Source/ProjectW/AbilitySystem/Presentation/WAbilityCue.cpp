// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbilityCue.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

namespace
{
	float GetCueScale(const FWAbilityCueRow& Row)
	{
		return FMath::IsFinite(Row.EffectScale) ? FMath::Max(0.01f, Row.EffectScale) : 1.0f;
	}
}

void WAbilityCue::PlayBurst(const UObject* Context, const FDataTableRowHandle& Cue, const FVector& Location, const FRotator& Rotation)
{
	if (Cue.IsNull() || !IsValid(Context) || Location.ContainsNaN() || Rotation.ContainsNaN())
	{
		return;
	}

	// 행의 에셋 참조는 테이블과 함께 로드되므로 명중 중 동기 로딩을 요청하지 않는다.
	const FWAbilityCueRow* Row = Cue.GetRow<FWAbilityCueRow>(TEXT("Skill presentation"));
	if (!Row)
	{
		return;
	}

	if (Row->Effect)
	{
		const float Scale = GetCueScale(*Row);
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Context, Row->Effect, Location, Rotation, FVector(Scale), true, true,
			ENCPoolMethod::AutoRelease);
	}

	if (Row->Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(Context, Row->Sound, Location);
	}
}

void FWAbilityBeamCue::Start(AActor* Owner, const FDataTableRowHandle& Cue, const FVector& StartPoint, const FVector& EndPoint)
{
	const FWAbilityCueRow* Row = Cue.IsNull() ? nullptr : Cue.GetRow<FWAbilityCueRow>(TEXT("Beam presentation"));
	if (!IsValid(Owner) || !Row)
	{
		return;
	}

	Scale = GetCueScale(*Row);
	if (Row->Effect)
	{
		// 첫 프레임부터 올바른 끝점을 사용하도록 매개변수를 쓴 뒤 활성화한다.
		Niagara = UNiagaraFunctionLibrary::SpawnSystemAtLocation(Owner, Row->Effect, StartPoint,
			FRotator::ZeroRotator, FVector(Scale), false, false, ENCPoolMethod::None, false);
	}
	else if (Row->BeamMesh)
	{
		auto* Component = NewObject<UStaticMeshComponent>(Owner);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetStaticMesh(Row->BeamMesh);
		if (Row->BeamMaterial)
		{
			Component->SetMaterial(0, Row->BeamMaterial);
		}
		Component->RegisterComponentWithWorld(Owner->GetWorld());
		Mesh = Component;
	}

	if (Row->Sound)
	{
		Audio = UGameplayStatics::SpawnSoundAtLocation(Owner, Row->Sound, StartPoint);
	}

	Update(StartPoint, EndPoint);
	if (UNiagaraComponent* Component = Niagara.Get())
	{
		Component->Activate();
	}
}

void FWAbilityBeamCue::Update(const FVector& StartPoint, const FVector& EndPoint)
{
	if (UNiagaraComponent* Component = Niagara.Get())
	{
		Component->SetWorldLocation(StartPoint);
		Component->SetVariablePosition(TEXT("User.BeamStart"), StartPoint);
		Component->SetVariablePosition(TEXT("User.BeamEnd"), EndPoint);
	}

	if (UStaticMeshComponent* Component = Mesh.Get())
	{
		// 메시의 길이를 판정 구간에 맞추고 메시 원점이 중심에서 벗어난 경우도 보정한다.
		const FVector Segment = EndPoint - StartPoint;
		const double Length = Segment.Size();
		Component->SetVisibility(Length > UE_KINDA_SMALL_NUMBER);
		if (Length > UE_KINDA_SMALL_NUMBER)
		{
			const FBoxSphereBounds Bounds = Component->GetStaticMesh()->GetBounds();
			const FVector MeshScale(Scale, Scale, Length / FMath::Max(1.0, 2.0 * Bounds.BoxExtent.Z));
			const FQuat Rotation = FRotationMatrix::MakeFromZ(Segment).ToQuat();
			const FVector Center = (StartPoint + EndPoint) * 0.5;
			Component->SetWorldTransform(FTransform(Rotation, Center - Rotation.RotateVector(Bounds.Origin * MeshScale), MeshScale));
		}
	}

	if (UAudioComponent* Component = Audio.Get())
	{
		Component->SetWorldLocation(StartPoint);
	}
}

void FWAbilityBeamCue::Stop()
{
	if (UNiagaraComponent* Component = Niagara.Get())
	{
		Component->DestroyComponent();
	}
	if (UStaticMeshComponent* Component = Mesh.Get())
	{
		Component->DestroyComponent();
	}
	if (UAudioComponent* Component = Audio.Get())
	{
		Component->Stop();
	}
	Niagara.Reset();
	Mesh.Reset();
	Audio.Reset();
}
