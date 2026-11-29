// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireSource.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "UObject/ConstructorHelpers.h"

AWFireSource::AWFireSource()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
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
	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TestFireStatus"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetAbsolute(false, false, true);
	StatusText->SetRelativeLocation(FVector(0, 0, 155));
	StatusText->SetRelativeRotation(FRotator(0, 180, 0));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(30);
}

void AWFireSource::BeginPlay()
{
	Super::BeginPlay();
	IntactMaterial = Body->GetMaterial(0);
	UpdateTestVisual();
}

void AWFireSource::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateTestVisual();
}

float AWFireSource::GetIntensity() const
{
	return FireState->GetIntensity();
}

bool AWFireSource::IsExtinguished() const
{
	return FireState->IsExtinguished();
}

void AWFireSource::UpdateTestVisual()
{
	// 테스트용 임시 표현이다. 꺼져도 원래 오브젝트는 남고 완전연소 때만 재 머티리얼로 바꾼다.
	const bool bAsh = FireState->IsBurnedOut();
	const float ReignitionRemaining = FireState->GetReignitionCooldownRemaining();
	StatusText->SetText(FText::FromString(bAsh ? TEXT("[TEST] ASH\nNO REIGNITION") :
		ReignitionRemaining > 0 ? FString::Printf(TEXT("[TEST] OUT\nREIGNITE IN %.1fs\nRESIST %.0f"), ReignitionRemaining, FireState->GetBurnResistance()) :
		FString::Printf(TEXT("[TEST] FIRE %.0f\nRESIST %.0f"), GetIntensity(), FireState->GetBurnResistance())));
	StatusText->SetTextRenderColor(bAsh ? FColor::Silver : IsExtinguished() ? FColor::Green : FColor::Orange);
	FlameVisual->SetVisibility(!IsExtinguished());
	AshVisual->SetVisibility(bAsh);
	Body->SetVisibility(!bAsh || bGroundTile);
	Body->SetCollisionEnabled(bAsh && !bGroundTile ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	if (bAsh && AshMaterial)
	{
		Body->SetMaterial(0, AshMaterial);
		AshVisual->SetMaterial(0, AshMaterial);
	}
	else if (IntactMaterial)
		Body->SetMaterial(0, IntactMaterial);
}
