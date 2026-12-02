// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireSource.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "UObject/ConstructorHelpers.h"

AWFireSource::AWFireSource()
{
	PrimaryActorTick.bCanEverTick = false;
	FireState = CreateDefaultSubobject<UWFireStateComponent>(TEXT("FireState"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TestFireBody"));
	SetRootComponent(Body);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cube"));
	Body->SetStaticMesh(Mesh.Object);
	// 실제 오브젝트 몸체만 투사체를 받는다. 타일은 바닥 높이의 같은 충돌체를 사용한다.
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Block);
	Body->SetCanEverAffectNavigation(false);
	FlameVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TestFlameVisual"));
	FlameVisual->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FlameMesh(TEXT("/Engine/BasicShapes/Cone"));
	FlameVisual->SetStaticMesh(FlameMesh.Object);
	FlameVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameVisual->SetCanEverAffectNavigation(false);
	FlameVisual->SetAbsolute(false, false, true);
	FlameVisual->SetRelativeLocation(FVector(0, 0, 75));
	FlameVisual->SetRelativeScale3D(FVector(0.8f, 0.8f, 1));
	AshVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TestAshVisual"));
	AshVisual->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> AshMesh(TEXT("/Engine/BasicShapes/Sphere"));
	AshVisual->SetStaticMesh(AshMesh.Object);
	AshVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AshVisual->SetCanEverAffectNavigation(false);
	AshVisual->SetAbsolute(false, false, true);
	AshVisual->SetRelativeLocation(FVector(0, 0, -45));
	AshVisual->SetRelativeScale3D(FVector(1.1f, 1.1f, 0.15f));

	FlameEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FlameEffect"));
	FlameEffect->SetupAttachment(RootComponent);
	FlameEffect->SetAbsolute(false, false, true);
	FlameEffect->SetRelativeLocation(FlameVisual->GetRelativeLocation());
	FlameEffect->SetAutoActivate(false);
}

void AWFireSource::BeginPlay()
{
	Super::BeginPlay();
	// 컴포넌트 초기 발화가 이미 처리됐으므로 구독 뒤 현재 값으로 첫 화면을 맞춘다.
	FireState->OnAppearanceChanged.AddUObject(this, &ThisClass::UpdateAppearance);
	UpdateAppearance();
}

float AWFireSource::GetIntensity() const
{
	return FireState->GetIntensity();
}

bool AWFireSource::IsExtinguished() const
{
	return FireState->IsExtinguished();
}

void AWFireSource::UpdateAppearance()
{
	const bool bAsh = FireState->IsBurnedOut();
	const bool bBurning = !IsExtinguished() && !bAsh;
	const bool bUseLoop = bBurning && FlameEffect->GetAsset() != nullptr;
	// 에셋 미지정 상태에서도 현재 사용 중인 임시 불꽃으로 연소 여부를 알아볼 수 있다.
	FlameVisual->SetVisibility(bBurning && !bUseLoop);
	if (bUseLoop)
	{
		const float IntensityFraction = FMath::Clamp(GetIntensity() / FireState->MaximumIntensity, 0.0f, 1.0f);
		FlameEffect->SetVariableFloat(TEXT("User.FireIntensity"), IntensityFraction);
		if (!bFlameLoopRequested)
		{
			FlameEffect->Activate(true);
		}
	}
	else if (bFlameLoopRequested)
	{
		FlameEffect->Deactivate();
	}
	bFlameLoopRequested = bUseLoop;

	AshVisual->SetVisibility(bAsh && (!bGroundTile || !AshMaterial));
	if (bAsh)
	{
		// 소품의 완전연소만 충돌을 없앤다. 바닥은 몸체를 재 머티리얼로 바꾸고 지지는 유지한다.
		if (bGroundTile)
		{
			if (AshMaterial)
			{
				Body->SetMaterial(0, AshMaterial);
			}
		}
		else
		{
			Body->SetVisibility(false);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (AshMaterial)
			{
				AshVisual->SetMaterial(0, AshMaterial);
			}
		}
	}
}
