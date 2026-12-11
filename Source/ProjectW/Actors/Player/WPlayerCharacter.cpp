// Copyright (C) 2026 TeamW. All Rights Reserved.


#include "WPlayerCharacter.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "Animation/WPlayerAnimInstance.h"

#include "EnhancedInputComponent.h"
#include "ProjectW/AbilitySystem/Input/WHotbarInputComponent.h"
#include "ProjectW/Items/Inventory/WInventoryComponent.h"
#include "ProjectW/Items/Rewards/WRuneRewardSession.h"
#include "ProjectW/AbilitySystem/Variants/WMissionVariantComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Progression/WLearnedSkillsComponent.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Core/Framework/WPlayerController.h"

AWPlayerCharacter::AWPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UWStatusCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;
	// 몸 전체의 상태 수명은 계열 공용 컴포넌트 하나가 소유한다.
	StatusEffects = CreateDefaultSubobject<UWStatusEffectComponent>(TEXT("StatusEffects"));
	StatusEffects->ActorTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Character")));
	SkillComponent = CreateDefaultSubobject<UWSkillComponent>(TEXT("SkillComponent"));
	HealthComponent = CreateDefaultSubobject<UWHealthComponent>(TEXT("HealthComponent"));
	CombatTeam = CreateDefaultSubobject<UWCombatTeamComponent>(TEXT("CombatTeam"));
	LearnedSkills = CreateDefaultSubobject<UWLearnedSkillsComponent>(TEXT("LearnedSkills"));
	HotbarInput = CreateDefaultSubobject<UWHotbarInputComponent>(TEXT("HotbarInput"));
	Inventory = CreateDefaultSubobject<UWInventoryComponent>(TEXT("Inventory"));
	RuneRewardSession = CreateDefaultSubobject<UWRuneRewardSession>(TEXT("RuneRewardSession"));
	MissionVariants = CreateDefaultSubobject<UWMissionVariantComponent>(TEXT("MissionVariants"));

	// 이동 캡슐은 볼트를 통과하고, 별도의 피격 캡슐은 볼트의 충돌 질의에만 응답한다.
	GetCapsuleComponent()->SetCollisionObjectType(WCollisionChannels::PlayerCharacter);
	GetCapsuleComponent()->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Ignore);
	GetMesh()->SetCollisionObjectType(WCollisionChannels::PlayerCharacter);
	GetMesh()->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Ignore);

	ProjectileHitCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("ProjectileHitCapsule"));
	ProjectileHitCapsule->SetupAttachment(GetCapsuleComponent());
	ProjectileHitCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ProjectileHitCapsule->SetCollisionObjectType(ECC_Pawn);
	ProjectileHitCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	ProjectileHitCapsule->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Block);
	ProjectileHitCapsule->SetGenerateOverlapEvents(false);
	ProjectileHitCapsule->SetCanEverAffectNavigation(false);

	SpringArmComp = CreateDefaultSubobject<USpringArmComponent>(FName("SpringArmComp"));
	SpringArmComp->SetupAttachment(RootComponent);
	SpringArmComp->bUsePawnControlRotation = false;
	SpringArmComp->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
	SpringArmComp->SetRelativeRotation(FRotator(-50.0f, 0.0f, 0.0f));
	SpringArmComp->TargetArmLength = 700.0f;

	MainCamera = CreateDefaultSubobject<UCameraComponent>(FName("MainCamera"));
	MainCamera->SetupAttachment(SpringArmComp);
	MainCamera->bUsePawnControlRotation = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	// FaceRotation 한 곳에서 몸 회전을 결정해 이동 컴포넌트와 이중 회전하지 않는다.
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->RotationRate =
		FRotator(0.0f, 720.0f, 0.0f);
}

void AWPlayerCharacter::BeginPlay()
{
	// 캐릭터 Blueprint에서 조정한 몸체 크기를 피격 영역에도 적용한다.
	const UCapsuleComponent* Body = GetCapsuleComponent();
	ProjectileHitCapsule->SetCapsuleSize(Body->GetUnscaledCapsuleRadius(), Body->GetUnscaledCapsuleHalfHeight());

	Super::BeginPlay();
	UpdateMovementSpeed();
	// 모든 컴포넌트의 BeginPlay 이후 장착한다. 생성 컴포넌트의 초기화 순서에 의존하지 않는다.
	LearnedSkills->BindToController(GetController());
	Inventory->BindProgression(GetController());
	// 사망은 캐릭터 조작만 닫는다. 실패 결과와 복귀는 미션 소유자가 별도로 처리한다.
	HealthComponent->OnDied.AddWeakLambda(this, [this]()
	{
		GetCharacterMovement()->DisableMovement();
		if (auto* PC = Cast<APlayerController>(GetController())) DisableInput(PC);
	});
}

void AWPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (UEnhancedInputComponent* IC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (AWPlayerController* PC = Cast<AWPlayerController>(GetController()))
		{
			IC->BindAction(
				PC->MoveAction,
				ETriggerEvent::Triggered,
				this,
				&AWPlayerCharacter::OnMoveAction
			);

			IC->BindAction(
				PC->InteractionAction,
				ETriggerEvent::Started,
				this,
				&AWPlayerCharacter::OnInteractionAction
			);

			HotbarInput->BindInput(IC);

			if (PC->SprintAction)
			{
				IC->BindAction(PC->SprintAction, ETriggerEvent::Started, this, &AWPlayerCharacter::OnSprintStarted);
				IC->BindAction(PC->SprintAction, ETriggerEvent::Completed, this, &AWPlayerCharacter::OnSprintStopped);
				IC->BindAction(PC->SprintAction, ETriggerEvent::Canceled, this, &AWPlayerCharacter::OnSprintStopped);
			}
		}
	}
}

void AWPlayerCharacter::UnPossessed()
{
	bSprintRequested = false;
	UpdateMovementSpeed();
	HotbarInput->Shutdown();
	LearnedSkills->Unbind();
	Inventory->UnbindProgression();
	SkillComponent->CancelAllAbilities();
	Super::UnPossessed();
}

void AWPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	LearnedSkills->BindToController(NewController);
	Inventory->BindProgression(NewController);
}

AActor* AWPlayerCharacter::FindInteractionTarget() const
{
	if (HealthComponent->IsDead())
		return nullptr;

	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes =
	{
		UEngineTypes::ConvertToObjectType(ECC_WorldStatic),
		UEngineTypes::ConvertToObjectType(ECC_WorldDynamic),
		UEngineTypes::ConvertToObjectType(ECC_Pawn)
	};

	const TArray<AActor*> IgnoreActors = {GetOwner(), const_cast<AWPlayerCharacter*>(this)};
	TArray<AActor*> Candidates;

	UKismetSystemLibrary::SphereOverlapActors(
		this,
		GetActorLocation(),
		300.0f,
		ObjectTypes,
		AActor::StaticClass(),
		IgnoreActors,
		Candidates
	);

	AActor* ClosestTarget = nullptr;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();

	for (AActor* Candidate : Candidates)
	{
		if (!IsValid(Candidate))
		{
			continue;
		}

		IWInteractable* Interactable = Cast<IWInteractable>(Candidate);

		if (!Interactable || !Interactable->CanInteract(const_cast<AWPlayerCharacter*>(this)))
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(
			GetActorLocation(),
			Candidate->GetActorLocation()
		);

		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestTarget = Candidate;
		}
	}

	return ClosestTarget;
}

void AWPlayerCharacter::SetMovementReferenceYaw(float NewYaw)
{
	MovementReferenceYaw = NewYaw;
}

void AWPlayerCharacter::FaceRotation(FRotator NewControlRotation, float DeltaTime)
{
	if (!Controller || Controller->IsLookInputIgnored() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	const float DeltaYaw = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, NewControlRotation.Yaw);
	const float MovingStep = MovingTurnRate * FMath::Max(0.0f, DeltaTime);
	float TurnStep = FMath::Clamp(DeltaYaw, -MovingStep, MovingStep);
	if (GetVelocity().SizeSquared2D() < FMath::Square(5.0f))
	{
		// 정지 중 몸의 방향은 발 디딤 클립을 따른다. 작은 각도 차이는 AnimGraph가 상체에 적용한다.
		UWPlayerAnimInstance* Anim = Cast<UWPlayerAnimInstance>(GetMesh()->GetAnimInstance());
		TurnStep = Anim ? Anim->ConsumeStandingTurnStep(DeltaTime) : 0.0f;
	}

	SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw + TurnStep, 0.0f));
}

void AWPlayerCharacter::OnSprintStarted(const FInputActionValue& Value)
{
	if (!HealthComponent->IsDead())
	{
		bSprintRequested = true;
		UpdateMovementSpeed();
	}
}

void AWPlayerCharacter::OnSprintStopped(const FInputActionValue& Value)
{
	bSprintRequested = false;
	UpdateMovementSpeed();
}

void AWPlayerCharacter::UpdateMovementSpeed()
{
	const UCurveFloat* Curve = bSprintRequested ? RunDirectionSpeed : WalkDirectionSpeed;
	GetCharacterMovement()->MaxWalkSpeed = Curve ? FMath::Max(1.0f, Curve->GetFloatValue(MovementDirectionAngle)) :
		(bSprintRequested ? RunSpeed : WalkSpeed);
	// 기본 이동 곡선을 덮어쓰지 않고 구조 성공의 Actor 수명 보정만 합성한다.
	GetCharacterMovement()->MaxWalkSpeed *= LearnedSkills->GetMovementMultiplier();
}

void AWPlayerCharacter::OnMoveAction(const FInputActionValue& value)
{
	if (!Controller || HealthComponent->IsDead())
	{
		return;
	}

	const FVector2D MoveInput = value.Get<FVector2D>();

	const FVector Direction = FRotator(0.0f, MovementReferenceYaw, 0.0f)
	                          .RotateVector(FVector(MoveInput.X, MoveInput.Y, 0.0f)).GetClampedToMaxSize(1.0f);

	MovementDirectionAngle = FMath::RadiansToDegrees(FMath::Atan2(
		FVector::DotProduct(Direction, GetActorRightVector()), FVector::DotProduct(Direction, GetActorForwardVector())));
	UpdateMovementSpeed();
	AddMovementInput(Direction);
}

void AWPlayerCharacter::OnInteractionAction(const FInputActionValue& value)
{
	AActor* TargetActor = FindInteractionTarget();

	if (!IsValid(TargetActor))
	{
		return;
	}

	if (IWInteractable* Interactable = Cast<IWInteractable>(TargetActor))
	{
		const bool bAccepted = Interactable->TryInteract(this);
	}
}
