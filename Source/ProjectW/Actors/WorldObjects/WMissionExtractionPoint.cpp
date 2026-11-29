// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionExtractionPoint.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "UObject/ConstructorHelpers.h"

AWMissionExtractionPoint::AWMissionExtractionPoint()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TestExtractionMarker"));
	SetRootComponent(Marker);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	Marker->SetStaticMesh(Mesh.Object);
	Marker->SetRelativeScale3D(FVector(2.5f, 2.5f, 0.15f));
	Marker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Marker->SetCollisionObjectType(ECC_WorldDynamic);
	Marker->SetCollisionResponseToAllChannels(ECR_Ignore);
	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TestExtractionStatus"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetAbsolute(false, false, true);
	StatusText->SetRelativeLocation(FVector(0, 0, 600));
	StatusText->SetRelativeRotation(FRotator(0, 180, 0));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(30);
}

bool AWMissionExtractionPoint::CanInteract(AActor* Interactor) const
{
	const auto* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>();
	return Mode && Mode->CanExtract(this, Cast<APawn>(Interactor));
}

bool AWMissionExtractionPoint::TryInteract(AActor* Interactor)
{
	auto* Mode = GetWorld()->GetAuthGameMode<AWMissionGameMode>();
	return Mode && Mode->TryExtract(this, Cast<APawn>(Interactor));
}

FText AWMissionExtractionPoint::GetInteractionText(AActor* Interactor) const
{
	return NSLOCTEXT("Mission", "Extract", "탈출하여 소방서로 귀환");
}

void AWMissionExtractionPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// 테스트용 임시 표시다. 정식 탈출 이펙트·HUD는 같은 상태 조회를 재사용한다.
	const auto* State = GetWorld()->GetGameState<AWMissionGameState>();
	const bool bReady = State && State->IsExtractionAvailable();
	StatusText->SetText(FText::FromString(bReady ? TEXT("[TEST] EXIT READY\nINTERACT") : TEXT("[TEST] EXIT LOCKED")));
	StatusText->SetTextRenderColor(bReady ? FColor::Green : FColor::Silver);
}
