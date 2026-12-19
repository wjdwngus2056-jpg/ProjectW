// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSpellVariantPickup.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"
#include "UObject/ConstructorHelpers.h"

AWSpellVariantPickup::AWSpellVariantPickup()
{
	InteractionBounds = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionBounds"));
	SetRootComponent(InteractionBounds);
	InteractionBounds->InitSphereRadius(45);
	InteractionBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBounds->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBounds->SetCanEverAffectNavigation(false);
	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(InteractionBounds);
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cylinder"));
	Marker->SetStaticMesh(Mesh.Object);
	Marker->SetRelativeScale3D(FVector(0.65, 0.65, 0.25));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Marker);
	Glow->SetIntensity(4000);
	Glow->SetLightColor(FLinearColor(0.2f, 0.8f, 1));
	Glow->SetAttenuationRadius(200);
	Glow->SetCastShadows(false);
	RewardId = FGuid::NewGuid();
}

bool AWSpellVariantPickup::CanInteract(AActor* Interactor) const
{
	const auto* Session = IsValid(Interactor) ? Interactor->FindComponentByClass<UWMissionVariantComponent>() : nullptr;
	return Interactor == GetOwner() && Session && Session->CanInteract(this);
}

bool AWSpellVariantPickup::TryInteract(AActor* Interactor)
{
	return CanInteract(Interactor) && Interactor->FindComponentByClass<UWMissionVariantComponent>()->Open(this);
}

FText AWSpellVariantPickup::GetInteractionText(AActor* Interactor) const
{
	return InteractionText;
}

void AWSpellVariantPickup::EndPlay(const EEndPlayReason::Type Reason)
{
	// 예상치 못한 제거도 열린 메뉴를 남기지 않는다. 닫기는 후보를 다시 추첨하지 않는다.
	if (auto* Session = GetOwner() ? GetOwner()->FindComponentByClass<UWMissionVariantComponent>() : nullptr)
		if (Session->GetOpenReward() == this)
			Session->Close();
	Super::EndPlay(Reason);
}
