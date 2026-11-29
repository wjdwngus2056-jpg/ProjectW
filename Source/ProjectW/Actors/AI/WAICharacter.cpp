// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAICharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProjectW/AI/Controller/WAIController.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "UObject/ConstructorHelpers.h"

AWAICharacter::AWAICharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	AIControllerClass = AWAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Health = CreateDefaultSubobject<UWHealthComponent>(TEXT("Health"));
	Team = CreateDefaultSubobject<UWCombatTeamComponent>(TEXT("Team"));
	Skills = CreateDefaultSubobject<UWSkillComponent>(TEXT("Skills"));
	// 박스·문구는 테스트용이며 정식 모델/피격·사망 연출로 교체한다.
	PrototypeBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrototypeBody"));
	PrototypeBody->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	PrototypeBody->SetStaticMesh(Cube.Object);
	PrototypeBody->SetRelativeScale3D(FVector(0.7, 0.7, 1.4));
	PrototypeBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrototypeBody->SetCanEverAffectNavigation(false);
	PrototypeStatus = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PrototypeStatus"));
	PrototypeStatus->SetupAttachment(RootComponent);
	PrototypeStatus->SetRelativeLocation(FVector(0, 0, 125));
	PrototypeStatus->SetRelativeRotation(FRotator(0, 180, 0));
	PrototypeStatus->SetHorizontalAlignment(EHTA_Center);
	PrototypeStatus->SetWorldSize(26);
}

void AWAICharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// 프로필은 공유 정의다. Actor별 관계와 이동 설정으로 복사하고 런타임 값을 되쓰지 않는다.
	if (Profile)
	{
		Team->TeamId = Profile->TeamId;
		Team->HostileTeamIds = Profile->HostileTeamIds;
		GetCharacterMovement()->MaxWalkSpeed = FMath::Max(1.0f, Profile->MoveSpeed);
	}
}

void AWAICharacter::BeginPlay()
{
	Super::BeginPlay();
	Health->OnDied.AddUObject(this, &ThisClass::HandleDeath);
	Health->OnDamaged.AddWeakLambda(this, [this](float, AActor*) { HitFlashUntil = GetWorld()->GetTimeSeconds() + 0.3; });
	if (auto* AI = Cast<AWAIController>(GetController()); AI && bTestFollowPlayer)
	{
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			if (It->IsPlayerControlled())
			{
				AI->SetFollowLeader(*It);
				break;
			}
		}
	}
	SetAgentEnabled(!bStartsDormant);
}

bool AWAICharacter::IsAgentEnabled() const
{
	return bAgentEnabled && !Health->IsDead();
}

void AWAICharacter::SetAgentEnabled(bool bEnabled)
{
	bAgentEnabled = bEnabled && !Health->IsDead() && Profile != nullptr;
	Health->SetDamageEnabled(bAgentEnabled);
	Skills->SetSkillsEnabled(bAgentEnabled);
	if (auto* AI = Cast<AWAIController>(GetController()))
	{
		if (bAgentEnabled) AI->StartAgent(); else AI->StopAgent();
	}
}

void AWAICharacter::HandleDeath()
{
	SetAgentEnabled(false);
	GetCharacterMovement()->DisableMovement();
	// 시체는 남겨 사망/중복 타격을 확인하되 이동·투사체·길찾기는 막지 않는다.
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrototypeBody->SetRelativeScale3D(FVector(0.9, 0.9, 0.2));
	PrototypeBody->SetRelativeLocation(FVector(0, 0, -75));
}

void AWAICharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWAbility* Ability = Skills->GetEquippedAbility(EWAbilitySlot::BasicAttack);
	const TCHAR* Status = Health->IsDead() ? TEXT("DEAD") : !bAgentEnabled ? TEXT("WAIT") :
		Ability && Ability->GetState() == EWAbilityState::Preparing ? TEXT("WINDUP") : bTestFollowPlayer ? TEXT("FOLLOW") : TEXT("HOSTILE");
	PrototypeStatus->SetText(FText::FromString(FString::Printf(TEXT("[TEST] %s\nHP %.0f / %.0f  T%d"), Status, Health->GetHealth(), Health->MaxHealth, Team->TeamId)));
	PrototypeStatus->SetTextRenderColor(Health->IsDead() ? FColor::Silver : GetWorld()->GetTimeSeconds() < HitFlashUntil ? FColor::Red : bTestFollowPlayer ? FColor::Cyan : FColor::Orange);
}

void AWAICharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	SetAgentEnabled(false);
	Super::EndPlay(Reason);
}
