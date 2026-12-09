// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WFirePassage.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NavAreas/NavArea_Null.h"
#include "NavigationSystem.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"

AWFirePassage::AWFirePassage()
{
	// 소품을 젖은 낮은 더미로 바꿔도 통로 크기·Actor 위치는 움직이지 않게 루트를 분리한다.
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PassageRoot")));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(FVector(0, 0, 60));
	Body->SetRelativeScale3D(FVector(1.2, 6.6, 1.2));
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(WCollisionChannels::PlayerCharacter, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	AshVisual->SetRelativeLocation(FVector(0, 0, -45));
	FireState->bStartsBurning = true;

	PassageBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("PassageBlocker"));
	PassageBlocker->SetupAttachment(RootComponent);
	PassageBlocker->SetRelativeLocation(FVector(0, 0, 110));
	PassageBlocker->SetBoxExtent(FVector(90, 330, 110));
	PassageBlocker->SetCollisionObjectType(ECC_WorldDynamic);
	PassageBlocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	PassageBlocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	PassageBlocker->SetCollisionResponseToChannel(WCollisionChannels::PlayerCharacter, ECR_Block);
	PassageBlocker->SetGenerateOverlapEvents(false);
	// 바닥 자체를 도려내지 않고 Null 영역만 수정해야 진압 뒤 기존 NavMesh 면이 다시 열린다.
	PassageBlocker->bDynamicObstacle = true;
	PassageBlocker->SetAreaClassOverride(UNavArea_Null::StaticClass());
	PassageBlocker->SetCanEverAffectNavigation(true);
}

void AWFirePassage::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SetPassageWidth(PassageWidth);
	if (!HasActorBegunPlay())
	{
		ApplyPassageState(FireState->bStartsBurning, false);
	}
}

void AWFirePassage::SetPassageWidth(float Width)
{
	if (FMath::IsFinite(Width) && Width > 0)
	{
		PassageWidth = Width;
		PassageBlocker->SetBoxExtent(FVector(90, Width * 0.5f, 110));
	}
}

void AWFirePassage::BeginPlay()
{
	Super::BeginPlay();
	// 발화·진압·완전연소·재발화 모두 기존 가연성 상태의 같은 알림에서 갱신한다.
	FireState->OnAppearanceChanged.AddUObject(this, &ThisClass::RefreshPassage);
	RefreshPassage();
}

void AWFirePassage::RefreshPassage()
{
	ApplyPassageState(!FireState->IsExtinguished() && !FireState->IsBurnedOut(), FireState->IsBurnedOut());
}

void AWFirePassage::ApplyPassageState(bool bBurning, bool bBurnedOut)
{
	const bool bPassageChanged = PassageBlocker->IsCollisionEnabled() != bBurning;
	PassageBlocker->SetAreaClassOverride(bBurning ? UNavArea_Null::StaticClass() : nullptr);
	PassageBlocker->SetCollisionEnabled(bBurning ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bPassageChanged && PassageBlocker->IsRegistered())
	{
		// ShapeComponent의 AreaClass 변경 자체는 갱신을 요청하지 않으므로 개폐 전이에서만 다시 등록한다.
		FNavigationSystem::UpdateComponentData(*PassageBlocker);
	}
	// 테스트용 임시 표현: 진압한 적재물이 낮은 젖은 더미가 되어 실제 통과 공간을 드러낸다.
	if (bUseModeledDebris)
	{
		Body->SetRelativeRotation(FRotator(0, 90, 90));
		Body->SetRelativeLocation(FVector(-90, 0, bBurning ? 38 : 9.5));
		Body->SetRelativeScale3D(FVector(1, bBurning ? 1 : 0.25, 1));
	}
	else
	{
		Body->SetRelativeLocation(FVector(0, 0, bBurning ? 60 : 6));
		Body->SetRelativeScale3D(FVector(1.2, 6.6, bBurning ? 1.2 : 0.12));
	}
	Body->SetVisibility(!bBurnedOut);
	// 젖은 더미도 확산 후보·속성 명중 질의에는 남겨 재점화 규칙을 계속 공유한다.
	Body->SetCollisionEnabled(bBurnedOut ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

void AWFirePassage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 월드 종료의 시뮬레이션 정지 알림에서 이미 제거 중인 충돌을 갱신하지 않는다.
	FireState->OnAppearanceChanged.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}
