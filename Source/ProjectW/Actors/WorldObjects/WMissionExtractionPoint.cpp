// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WMissionExtractionPoint.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/Mission/Framework/WMissionGameMode.h"
#include "UObject/ConstructorHelpers.h"

AWMissionExtractionPoint::AWMissionExtractionPoint()
{
	PrimaryActorTick.bCanEverTick = false;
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
	// 지점 표식은 길 찾기에 사용하고, 현재 탈출 가능 여부는 미션 HUD에 표시한다.
	StatusText->SetText(NSLOCTEXT("Mission", "ExtractionMarker", "탈출 지점"));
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
