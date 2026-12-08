// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WMissionPanel.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"

AWMissionPanel::AWMissionPanel()
{
	PrimaryActorTick.bCanEverTick = false;

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	SetRootComponent(InteractionBox);
	InteractionBox->SetBoxExtent(FVector(50.0f, 50.0f, 100.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

bool AWMissionPanel::CanInteract(AActor* Interactor) const
{
	const APawn* Pawn = Cast<APawn>(Interactor);
	const UWorld* World = GetWorld();
	const auto* Station = World ? World->GetAuthGameMode<AWFireStationGameMode>() : nullptr;
	if (!IsValid(Pawn) || Pawn->GetWorld() != World || !Station ||
		!Station->CanOpenMissionBoard(Cast<APlayerController>(Pawn->GetController())))
	{
		return false;
	}

	const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Interactor->GetActorLocation());
	return DistanceSquared <= FMath::Square(InteractionDistance);
}

bool AWMissionPanel::TryInteract(AActor* Interactor)
{
	// 실행 직전에도 요청자, 거리와 GameMode를 다시 확인한다.
	if (!CanInteract(Interactor))
	{
		return false;
	}

	if (AWFireStationGameMode* GameMode = GetWorld()->GetAuthGameMode<AWFireStationGameMode>())
	{
		// 직접 선택하지 않고 상호작용한 플레이어에게 현재의 제안 목록을 연다.
		return GameMode->RequestMissionBoard(Cast<APlayerController>(CastChecked<APawn>(Interactor)->GetController()));
	}

	return false;
}

FText AWMissionPanel::GetInteractionText(AActor* Interactor) const
{
	return NSLOCTEXT("Interaction", "OpenMissionBoard", "미션 게시판 열기");
}
