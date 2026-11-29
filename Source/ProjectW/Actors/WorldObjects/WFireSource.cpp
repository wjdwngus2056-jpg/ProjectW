// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireSource.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Mission/Objectives/WMissionObjectiveComponent.h"
#include "UObject/ConstructorHelpers.h"

AWFireSource::AWFireSource()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	FireState = CreateDefaultSubobject<UWFireStateComponent>(TEXT("FireState"));
	Objective = CreateDefaultSubobject<UWMissionObjectiveComponent>(TEXT("Objective"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TestFireBody"));
	SetRootComponent(Body);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	Body->SetStaticMesh(Mesh.Object);
	Body->SetRelativeScale3D(FVector(1.2f, 1.2f, 2));
	// 진압의 Visibility 광선에는 닿고 캐릭터 이동·전투 투사체는 막지 않는 임시 대상이다.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TestFireStatus"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetAbsolute(false, false, true);
	StatusText->SetRelativeLocation(FVector(0, 0, 100));
	StatusText->SetRelativeRotation(FRotator(0, 180, 0));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(30);
}

void AWFireSource::BeginPlay()
{
	Super::BeginPlay();
	UpdateTestVisual();
}

void AWFireSource::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateTestVisual();
}

bool AWFireSource::CanSuppress() const
{
	return !FireState->IsExtinguished() && Objective->CanReportCompletion();
}

bool AWFireSource::TrySuppress(float Amount)
{
	if (!CanSuppress() || !FMath::IsFinite(Amount) || Amount <= 0)
		return false;

	// 마지막 진압량은 최초 목표 보고가 수락되어야 적용한다. 거부된 완료로 목표가 유실되지 않는다.
	if (Amount >= FireState->GetIntensity() && !Objective->TryComplete())
		return false;

	FireState->ApplySuppression(Amount);
	if (FireState->IsExtinguished())
		UE_LOG(LogTemp, Log, TEXT("FireSuppression Extinguished Objective=%s"), *Objective->GetObjectiveId().ToString());

	UpdateTestVisual();
	return true;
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
	// 테스트용 임시 월드 표시. 상태 판정은 도형 크기나 문구를 읽지 않는다.
	StatusText->SetText(FText::FromString(IsExtinguished() ? TEXT("[TEST] FIRE OUT") :
		FString::Printf(TEXT("[TEST] FIRE %.0f\n%s"), GetIntensity(), CanSuppress() ? TEXT("HOLD E") : TEXT("LOCKED"))));
	StatusText->SetTextRenderColor(IsExtinguished() ? FColor::Green : FColor::Orange);
	Body->SetVisibility(!IsExtinguished());
	Body->SetCollisionEnabled(IsExtinguished() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}
