// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WTrainingNpc.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "WTrainingDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/FireStation/Framework/WFireStationGameMode.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"

AWTrainingNpc::AWTrainingNpc()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	// 몸 전체의 상태 수명은 계열 공용 컴포넌트 하나가 소유한다.
	StatusEffects = CreateDefaultSubobject<UWStatusEffectComponent>(TEXT("StatusEffects"));
	StatusEffects->ActorTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Character")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	// 외형·크기·재질은 저장 Blueprint에서 편집한다. 후보 탐색용 충돌만 공통 설정한다.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	Body->SetGenerateOverlapEvents(true);
	NameLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameLabel"));
	NameLabel->SetupAttachment(RootComponent);
}

void AWTrainingNpc::BeginPlay()
{
	Super::BeginPlay();
	const auto* PC = GetWorld()->GetFirstPlayerController();
	Progression = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (Progression.IsValid())
		Progression->OnChanged.AddUObject(this, &ThisClass::RefreshRecruitment);
	RefreshRecruitment();
}

void AWTrainingNpc::RefreshRecruitment()
{
	const bool bRecruited = Progression.IsValid() && Progression->IsReady() &&
		Progression->GetState().RecruitedNpcIds.Contains(NpcId);
	SetActorHiddenInGame(!bRecruited);
	SetActorEnableCollision(bRecruited);
	if (const auto* Npc = Progression.IsValid() ? Progression->GetTrainingRules().Find(NpcId) : nullptr)
		NameLabel->SetText(Npc->DisplayName);
}

bool AWTrainingNpc::CanInteract(AActor* Interactor) const
{
	const auto* Pawn = Cast<APawn>(Interactor);
	const auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const auto* Health = Pawn ? Pawn->FindComponentByClass<UWHealthComponent>() : nullptr;
	const auto* Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	const auto* Profile = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>() : nullptr;
	// 메뉴가 열려 있어도 실행 시 같은 검증을 사용한다. 이동 요청 후의 훈련과 죽은 요청자는 거부한다.
	return IsValid(Pawn) && Pawn->GetWorld() == GetWorld() && PC && PC->IsLocalController() && Station &&
		!Station->IsMissionTravelRequested() && (!Health || !Health->IsDead()) && Profile && Profile->IsReady() &&
		!Profile->HasPendingSettlement() && Profile->GetState().RecruitedNpcIds.Contains(NpcId) &&
		Profile->GetTrainingRules().Find(NpcId) && FMath::IsFinite(InteractionDistance) && InteractionDistance > 0 &&
		FVector::DistSquared(GetActorLocation(), Pawn->GetActorLocation()) <= FMath::Square(InteractionDistance);
}

bool AWTrainingNpc::TryInteract(AActor* Interactor)
{
	if (!CanInteract(Interactor))
		return false;
	auto* Station = GetWorld()->GetAuthGameMode<AWFireStationGameMode>();
	if (!Station->OnTrainingRequested.IsBound())
		return false;
	SessionOwner = Cast<APlayerController>(Cast<APawn>(Interactor)->GetController());
	SessionPawn = Cast<APawn>(Interactor);
	SessionId = FGuid::NewGuid();
	Station->OnTrainingRequested.Broadcast(SessionOwner.Get(), this, SessionId);
	return true;
}

bool AWTrainingNpc::IsTrainingSession(const APlayerController* Requester, FGuid Token) const
{
	return Token.IsValid() && Token == SessionId && Requester && Requester == SessionOwner.Get() &&
		SessionPawn.IsValid() && Requester->GetPawn() == SessionPawn.Get() && CanInteract(SessionPawn.Get());
}

void AWTrainingNpc::EndTrainingSession(FGuid Token)
{
	if (SessionId != Token)
		return;
	SessionId.Invalidate();
	SessionOwner.Reset();
	SessionPawn.Reset();
}

FText AWTrainingNpc::GetInteractionText(AActor* Interactor) const
{
	const auto* Npc = Progression.IsValid() ? Progression->GetTrainingRules().Find(NpcId) : nullptr;
	return Npc ? FText::Format(WTrainingText(TEXT("Interact")), Npc->DisplayName) : FText::GetEmpty();
}

void AWTrainingNpc::EndPlay(const EEndPlayReason::Type Reason)
{
	EndTrainingSession(SessionId);
	if (Progression.IsValid())
		Progression->OnChanged.RemoveAll(this);
	Progression.Reset();
	Super::EndPlay(Reason);
}
