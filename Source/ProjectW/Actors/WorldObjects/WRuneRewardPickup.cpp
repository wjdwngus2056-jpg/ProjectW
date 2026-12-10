// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneRewardPickup.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Items/Rewards/WRuneRewardSession.h"
#include "ProjectW/Mission/Framework/WMissionGameState.h"
#include "UObject/ConstructorHelpers.h"

AWRuneRewardPickup::AWRuneRewardPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	InteractionBounds = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionBounds"));
	SetRootComponent(InteractionBounds);
	InteractionBounds->InitSphereRadius(45);
	InteractionBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBounds->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBounds->SetCanEverAffectNavigation(false);
	Stone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stone"));
	Stone->SetupAttachment(RootComponent);
	Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stone->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Sphere"));
	Stone->SetStaticMesh(Mesh.Object);
	Stone->SetRelativeScale3D(FVector(0.5));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetIntensity(4000);
	Glow->SetLightColor(FLinearColor(0.15f, 1, 0.75f));
	Glow->SetAttenuationRadius(240);
	Glow->SetCastShadows(false);
}

bool AWRuneRewardPickup::InitializeReward(const FWRuneDropProfile& Profile, FGuid Attempt, int32 Seed)
{
	if (RewardId.IsValid() || !Attempt.IsValid())
		return false;
	FString Error;
	if (!Catalog.Load(*GetDefault<UWItemSettings>(), Error))
	{
		UE_LOG(LogWItems, Error, TEXT("RuneReward catalog: %s"), *Error);
		return false;
	}
	Candidates = WRuneRewards::Roll(Profile, Catalog, Seed);
	if (Candidates.IsEmpty())
	{
		UE_LOG(LogWItems, Warning, TEXT("RuneReward has no eligible entries"));
		return false;
	}
	AttemptId = Attempt;
	RewardId = FGuid::NewGuid();
	UE_LOG(LogWItems, Log, TEXT("RuneReward fixed Id=%s Attempt=%s Seed=%d Candidates=%s"), *RewardId.ToString(),
		*AttemptId.ToString(), Seed, *FString::JoinBy(Candidates, TEXT(","), [](FName Id) { return Id.ToString(); }));
	return true;
}

void AWRuneRewardPickup::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Mission = GetWorld()->GetGameState<AWMissionGameState>())
		Mission->OnMissionStateChanged.AddUObject(this, &ThisClass::MissionChanged);
}

bool AWRuneRewardPickup::IsMissionActive() const
{
	const auto* Mission = GetWorld()->GetGameState<AWMissionGameState>();
	return Mission && Mission->GetAttemptId() == AttemptId && !Mission->HasResult() &&
		(Mission->GetPhase() == EWMissionPhase::InProgress || Mission->IsExtractionAvailable());
}

bool AWRuneRewardPickup::CanInteract(AActor* Interactor) const
{
	const auto* Pawn = Cast<APawn>(Interactor);
	const auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const auto* Health = Pawn ? Pawn->FindComponentByClass<UWHealthComponent>() : nullptr;
	const auto* Inventory = Pawn ? Pawn->FindComponentByClass<UWInventoryComponent>() : nullptr;
	if (!IsMissionActive() || bConsumed || bGrantInProgress || IsActorBeingDestroyed() || Candidates.IsEmpty() ||
		!IsValid(Pawn) || Pawn->GetWorld() != GetWorld() || !PC || !PC->IsLocalController() || PC->GetPawn() != Pawn ||
		!Health || Health->IsDead() || !Inventory || Inventory->GetActiveAttempt() != AttemptId ||
		!Pawn->FindComponentByClass<UWRuneRewardSession>() || FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) > FMath::Square(300.0))
		return false;
	FVector End = GetActorLocation();
	End.Z = Pawn->GetActorLocation().Z;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(RuneReward), false, Pawn);
	Query.AddIgnoredActor(this);
	return !GetWorld()->LineTraceTestByChannel(Pawn->GetActorLocation(), End, ECC_Visibility, Query);
}

bool AWRuneRewardPickup::TryInteract(AActor* Interactor)
{
	if (!CanInteract(Interactor))
		return false;
	auto* Session = Interactor->FindComponentByClass<UWRuneRewardSession>();
	if (!Session->Open(this))
		return false;
	OpenSession = Session;
	return true;
}

FText AWRuneRewardPickup::GetInteractionText(AActor* Interactor) const
{
	// 플레이 문구는 보상 Blueprint에서 지정하며 C++에 화면 문장을 작성하지 않는다.
	return InteractionText;
}

EWRuneClaimResult AWRuneRewardPickup::TryClaim(UWRuneRewardSession* Requester, FGuid ExpectedReward, FName RuneId)
{
	if (!IsValid(Requester) || Requester->GetReward() != this || ExpectedReward != RewardId ||
		!Candidates.Contains(RuneId) || !CanInteract(Requester->GetOwner()))
		return EWRuneClaimResult::Unavailable;
	// 지급 알림에서 중복 클릭/종료가 재진입해도 두 번 지급하지 않는다. 실패 시 후보는 그대로 남긴다.
	TGuardValue<bool> GrantGuard(bGrantInProgress, true);
	auto* Inventory = Requester->GetOwner()->FindComponentByClass<UWInventoryComponent>();
	const auto* Definition = Catalog.Find(RuneId);
	if (!Definition || !(Definition->bMaterial ? Inventory->TryRecoverMaterial(RuneId, AttemptId, RewardId) : Inventory->TryGrantItem(RuneId)))
		return EWRuneClaimResult::InventoryFull;
	bConsumed = true;
	UE_LOG(LogWItems, Log, TEXT("RuneReward consumed Id=%s Selected=%s"), *RewardId.ToString(), *RuneId.ToString());
	Requester->Close();
	Destroy();
	return EWRuneClaimResult::Accepted;
}

void AWRuneRewardPickup::MissionChanged(const FWMissionStatus& Status)
{
	if (!IsMissionActive())
		Destroy();
}

void AWRuneRewardPickup::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Mission = GetWorld()->GetGameState<AWMissionGameState>())
		Mission->OnMissionStateChanged.RemoveAll(this);
	if (OpenSession.IsValid())
		OpenSession->CloseIfReward(this);
	Super::EndPlay(Reason);
}
