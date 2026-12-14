// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"

AWAIController::AWAIController()
{
	Senses = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Senses"));
	SetPerceptionComponent(*Senses);
	Sight = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Sight"));
	Sight->DetectionByAffiliation.bDetectEnemies = true;
	Sight->DetectionByAffiliation.bDetectFriendlies = true;
	Sight->DetectionByAffiliation.bDetectNeutrals = true;
	Senses->ConfigureSense(*Sight);
	Senses->SetDominantSense(UAISense_Sight::StaticClass());
	bStartAILogicOnPossess = false;
}

void AWAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn->HasActorBegunPlay())
		StartAgent();
}

void AWAIController::StartAgent()
{
	const auto* Agent = Cast<AWAICharacter>(GetPawn());
	const auto* Profile = Agent ? Agent->GetProfile() : nullptr;

	if (!Profile || !Profile->BehaviorTree || !Agent->IsAgentEnabled())
		return;
	if (Profile->bUseProximityAwareness &&
		(!FMath::IsFinite(Profile->CombatEnterRadius) || Profile->CombatEnterRadius <= 0 ||
		 !FMath::IsFinite(Profile->AlertRadius) || Profile->AlertRadius < Profile->CombatEnterRadius ||
		 !FMath::IsFinite(Profile->CombatExitRadius) || Profile->CombatExitRadius < Profile->AlertRadius ||
		 !FMath::IsFinite(Profile->AlertTurnRate) || Profile->AlertTurnRate <= 0))
	{
		UE_LOG(LogTemp, Error, TEXT("Invalid awareness distance/turn settings: %s"), *GetNameSafe(Agent));
		return;
	}

	// 동일 Controller가 몬스터와 NPC 모두 프로필의 시야·관계·트리를 사용한다.
	SetGenericTeamId(FGenericTeamId(Profile->TeamId));
	Sight->SightRadius = Profile->bUseProximityAwareness ? Profile->AlertRadius : FMath::Max(100.0f, Profile->SightRadius);
	Sight->LoseSightRadius = Profile->bUseProximityAwareness ? Profile->CombatExitRadius : Sight->SightRadius + 200;
	Sight->PeripheralVisionAngleDegrees = Profile->bUseProximityAwareness ? 180 : FMath::Clamp(Profile->SightHalfAngle, 0.0f, 180.0f);
	Senses->ConfigureSense(*Sight);
	Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), true);
	// 실제 승인된 피해만 반응한다. 후방 공격도 다음 시야 갱신을 기다리며 무반응으로 남지 않는다.
	auto* Health = Agent->FindComponentByClass<UWHealthComponent>();
	Health->OnDamaged.RemoveAll(this);
	Health->OnDamaged.AddUObject(this, &ThisClass::HandleDamaged);
	if (!RunBehaviorTree(Profile->BehaviorTree))
	{
		UE_LOG(LogTemp, Error, TEXT("Combat AI cannot run profile tree: %s"), *GetNameSafe(Agent));
		return;
	}

	if (GetBlackboardComponent())
		GetBlackboardComponent()->SetValueAsObject(TEXT("FollowLeader"), FollowLeader.Get());
}

void AWAIController::StopAgent()
{
	// 사망·종료·비활성화 때 추적과 인지 기억을 함께 비워 오래된 대상 요청을 막는다.
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	MoveTarget.Reset();
	AlertTarget.Reset();
	CombatTarget.Reset();
	DamageTarget.Reset();
	DamageKnownUntil = 0;
	if (GetPawn())
	{
		if (auto* Health = GetPawn()->FindComponentByClass<UWHealthComponent>())
			Health->OnDamaged.RemoveAll(this);
	}
	Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
	Senses->ForgetAll();

	if (BrainComponent)
		BrainComponent->StopLogic(TEXT("Agent disabled or dead"));

	if (GetBlackboardComponent())
	{
		GetBlackboardComponent()->ClearValue(TEXT("HostileTarget"));
		GetBlackboardComponent()->ClearValue(TEXT("AlertTarget"));
	}
}

void AWAIController::OnUnPossess()
{
	StopAgent();
	FollowLeader.Reset();
	NextAttackIndex = 0;
	Super::OnUnPossess();
}

ETeamAttitude::Type AWAIController::GetTeamAttitudeTowards(const AActor& Other) const
{
	if (UWCombatTeamComponent::AreHostile(GetPawn(), &Other))
		return ETeamAttitude::Hostile;

	const auto* Mine = GetPawn() ? GetPawn()->FindComponentByClass<UWCombatTeamComponent>() : nullptr;
	const auto* Theirs = Other.FindComponentByClass<UWCombatTeamComponent>();
	return Mine && Theirs && Mine->TeamId == Theirs->TeamId ? ETeamAttitude::Friendly : ETeamAttitude::Neutral;
}

void AWAIController::SetFollowLeader(AActor* Leader)
{
	// 합류 규칙이 아닌 외부에서 지정한 아군 이동 대상이다. 정식 명령/합류는 후속 범위다.
	FollowLeader = IsValid(Leader) && Leader->GetWorld() == GetWorld() ? Leader : nullptr;
	if (GetBlackboardComponent())
		GetBlackboardComponent()->SetValueAsObject(TEXT("FollowLeader"), FollowLeader.Get());
}

AActor* AWAIController::RefreshHostileTarget()
{
	if (const auto* Agent = Cast<AWAICharacter>(GetPawn()); Agent && Agent->GetProfile() && Agent->GetProfile()->bUseProximityAwareness)
	{
		UpdateAwareness();
		return CombatTarget.Get();
	}
	TArray<AActor*> Seen;
	Senses->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Seen);
	AActor* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (AActor* Candidate : Seen)
	{
		if (!WCombatQueries::IsLivingHostile(GetPawn(), Candidate))
			continue;

		const double Distance = GetPawn()->GetSquaredDistanceTo(Candidate);

		if (Distance < BestDistance)
		{
			Best = Candidate;
			BestDistance = Distance;
		}
	}

	if (GetBlackboardComponent())
		GetBlackboardComponent()->SetValueAsObject(TEXT("HostileTarget"), Best);

	return Best;
}

void AWAIController::HandleDamaged(float Amount, AActor* Source)
{
	const auto* Agent = Cast<AWAICharacter>(GetPawn());
	if (!Agent || !Agent->IsAgentEnabled() || !Agent->GetProfile()->bUseProximityAwareness ||
		!WCombatQueries::IsLivingHostile(Agent, Source) || Agent->GetDistanceTo(Source) > Agent->GetProfile()->CombatExitRadius)
		return;

	DamageTarget = Source;
	DamageKnownUntil = GetWorld()->GetTimeSeconds() + 1;
	UpdateAwareness();
}

void AWAIController::UpdateAwareness()
{
	const auto* Agent = Cast<AWAICharacter>(GetPawn());
	const auto* Profile = Agent ? Agent->GetProfile() : nullptr;
	if (!Agent || !Agent->IsAgentEnabled() || !Profile || !Profile->bUseProximityAwareness || !GetBlackboardComponent())
		return;

	TArray<AActor*> Seen;
	Senses->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Seen);
	// 근접 경계는 제한된 구체 질의로 후방까지 보완한다. 엔진 시야각의 정확한 180도 경계도 놓치지 않는다.
	const float QueryRadius = CombatTarget.IsValid() ? Profile->CombatExitRadius : Profile->AlertRadius;
	TArray<FOverlapResult> Nearby;
	GetWorld()->OverlapMultiByObjectType(Nearby, Agent->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(QueryRadius),
		FCollisionQueryParams(SCENE_QUERY_STAT(WAIAwareness), false, Agent));
	for (const auto& Hit : Nearby)
		if (AActor* Candidate = Hit.GetActor())
			Seen.AddUnique(Candidate);
	if (GetWorld()->GetTimeSeconds() < DamageKnownUntil && DamageTarget.IsValid())
		Seen.AddUnique(DamageTarget.Get());
	else
		DamageTarget.Reset();
	auto IsVisibleHostile = [&](AActor* Target)
	{
		// 인지 갱신 사이에 생긴 엄폐도 재검사한다. 바라보기/추적을 벽 너머 실제 위치 조회로 대신하지 않는다.
		return Seen.Contains(Target) && WCombatQueries::IsLivingHostile(Agent, Target) &&
			WCombatQueries::HasClearPath(Agent, Target->GetActorLocation(), Target);
	};
	AActor* Combat = CombatTarget.Get();
	if (!IsVisibleHostile(Combat) || Agent->GetDistanceTo(Combat) > Profile->CombatExitRadius)
		Combat = nullptr;
	AActor* Alert = Combat;
	double Nearest = MAX_dbl;
	if (!Combat)
	{
		for (AActor* Candidate : Seen)
		{
			if (!IsVisibleHostile(Candidate))
				continue;
			const float Distance = Agent->GetDistanceTo(Candidate);
			const bool bDamagedBy = Candidate == DamageTarget.Get() && Distance <= Profile->CombatExitRadius;
			if ((Distance <= Profile->AlertRadius || bDamagedBy) && Distance < Nearest)
			{
				Nearest = Distance;
				Alert = Candidate;
			}
		}
		if (Alert && (Nearest <= Profile->CombatEnterRadius || Alert == DamageTarget.Get()))
			Combat = Alert;
	}
	if (AlertTarget.Get() != Alert || CombatTarget.Get() != Combat)
	{
		UE_LOG(LogTemp, Log, TEXT("AI Awareness Agent=%s State=%s Target=%s"), *GetNameSafe(Agent),
			Combat ? TEXT("Combat") : Alert ? TEXT("Alert") : TEXT("Idle"), *GetNameSafe(Alert));
	}
	AlertTarget = Alert;
	CombatTarget = Combat;
	GetBlackboardComponent()->SetValueAsObject(TEXT("AlertTarget"), Alert);
	GetBlackboardComponent()->SetValueAsObject(TEXT("HostileTarget"), Combat);
}

bool AWAIController::RequestAttack(AWAICharacter* Agent, AActor* Target, const UWAbility* Ability)
{
	FWAbilityContext Request;
	Request.TargetActor = Target;
	const float Hold = Agent->GetProfile()->SkillHoldSeconds;
	Request.MaxHoldSeconds = FMath::IsFinite(Hold) ? FMath::Max(0.1f, Hold) : 1.5f;
	Request.AimDirection = (Target->GetActorLocation() - Agent->GetActorLocation()).GetSafeNormal2D();
	if (Request.AimDirection.IsNearlyZero())
		Request.AimDirection = Agent->GetActorForwardVector();
	else
		Agent->SetActorRotation(Request.AimDirection.Rotation());
	return Agent->FindComponentByClass<UWSkillComponent>()->TryActivateAbility(Ability->GetAbilityId(), Request).IsAccepted();
}

bool AWAIController::ExecuteDistanceAttack(AWAICharacter* Agent, AActor* Target, UWSkillComponent* Skills)
{
	const auto& Choices = Agent->GetProfile()->DistanceAttacks;
	const float Distance = Agent->GetDistanceTo(Target);
	const bool bClearShot = WCombatQueries::HasClearSkillPath(Agent, Target->GetTargetLocation(Agent), Target);
	const UWAbility* Approach = nullptr;
	float ApproachRange = 0;
	float SmallestGap = MAX_flt;
	for (int32 Offset = 0; Offset < Choices.Num(); ++Offset)
	{
		const int32 Index = (NextAttackIndex + Offset) % Choices.Num();
		const auto& Choice = Choices[Index];
		const UWAbility* Ability = Skills->FindAbility(Choice.AbilityId);
		if (!Ability || !FMath::IsFinite(Choice.MinimumDistance) || Choice.MinimumDistance < 0 ||
			!FMath::IsFinite(Choice.MaximumDistance) || Choice.MaximumDistance < 0 || Ability->GetAIUseRange() <= 0)
			continue;
		const float Range = Choice.MaximumDistance > 0 ? FMath::Min(Choice.MaximumDistance, Ability->GetAIUseRange()) : Ability->GetAIUseRange();
		if (Range < Choice.MinimumDistance || Skills->GetCooldownRemaining(Choice.AbilityId) > 0)
			continue;
		if (Distance >= Choice.MinimumDistance && Distance <= Range && bClearShot)
		{
			StopMovement();
			MoveTarget.Reset();
			if (RequestAttack(Agent, Target, Ability))
				NextAttackIndex = (Index + 1) % Choices.Num();
			return true;
		}
		// 너무 가까운 돌진을 강요하지 않는다. 사거리 밖의 준비된 후보 중 가장 짧게 접근할 공격을 고른다.
		if (Distance > Range && Distance - Range < SmallestGap)
		{
			SmallestGap = Distance - Range;
			Approach = Ability;
			ApproachRange = Range;
		}
	}
	if (Approach || !bClearShot)
		return RequestMoveToTarget(Target, bClearShot ? ApproachRange * 0.8f : 0);
	StopMovement();
	MoveTarget.Reset();
	return true;
}

bool AWAIController::RequestMoveToTarget(AActor* Target, float AcceptanceRadius)
{
	// 같은 경로를 짧은 판단 주기마다 재시작하지 않는다. 목표 변경·실패 때만 새 길을 요청한다.
	if (MoveTarget.Get() == Target && GetMoveStatus() == EPathFollowingStatus::Moving)
		return true;

	MoveTarget = Target;
	return MoveToActor(Target, AcceptanceRadius, false, true, true, nullptr, false) != EPathFollowingRequestResult::Failed;
}

bool AWAIController::TryExecuteAction(EWAIAction Action)
{
	auto* Agent = Cast<AWAICharacter>(GetPawn());

	if (!Agent || !Agent->IsAgentEnabled())
		return false;
	auto* Skills = Agent->FindComponentByClass<UWSkillComponent>();
	if (Skills->HasActiveAbility())
	{
		// 서비스/Decorator의 상태 전환이 진행 중 예고·연타·돌진 회복의 이동/방향을 덮어쓰지 않는다.
		StopMovement();
		return true;
	}
	if (Action == EWAIAction::WatchHostile)
	{
		UpdateAwareness();
		AActor* Target = AlertTarget.Get();
		if (!Target)
			return false;
		StopMovement();
		MoveTarget.Reset();
		const FRotator Wanted(0, (Target->GetActorLocation() - Agent->GetActorLocation()).Rotation().Yaw, 0);
		Agent->SetActorRotation(FMath::RInterpConstantTo(Agent->GetActorRotation(), Wanted, 0.2f, Agent->GetProfile()->AlertTurnRate));
		return true;
	}

	if (Action == EWAIAction::EngageHostile)
	{
		AActor* Target = RefreshHostileTarget();

		if (!Target)
			return false;

		if (!Agent->GetProfile()->DistanceAttacks.IsEmpty())
			return ExecuteDistanceAttack(Agent, Target, Skills);
		const UWAbility* Basic = Skills->GetEquippedAbility(EWAbilitySlot::BasicAttack);
		const UWAbility* Special = Skills->GetEquippedAbility(EWAbilitySlot::SpecialAttack);

		const bool bCanUseBasic = Basic && Basic->GetAIUseRange() > 0.0f;
		const bool bCanUseSpecial = Special && Special->GetAIUseRange() > 0.0f;
		const TArray<FName>& AttackIds = Agent->GetProfile()->AttackAbilityIds;
		if (AttackIds.IsEmpty() && !bCanUseBasic && !bCanUseSpecial)
		{
			return false;
		}

		// 사거리 안의 사용 가능한 특수 공격을 우선한다. 기본공격이 없으면 특수 공격 사거리로 접근한다.
		const float Distance = Agent->GetDistanceTo(Target);
		const bool bSpecialReady = bCanUseSpecial && Distance <= Special->GetAIUseRange() * 0.85f &&
			Skills->GetCooldownRemaining(Special->GetAbilityId()) <= 0.0f;
		const UWAbility* Ability = bSpecialReady || !bCanUseBasic ? Special : Basic;
		int32 SelectedIndex = INDEX_NONE;
		if (!AttackIds.IsEmpty())
		{
			Ability = nullptr;
			// 보스 종류별 분기 없이 프로필의 순서를 사용한다. 사거리/쿨다운 밖 후보는 다음 후보로 넘긴다.
			for (int32 Offset = 0; Offset < AttackIds.Num(); ++Offset)
			{
				const int32 Index = (NextAttackIndex + Offset) % AttackIds.Num();
				const UWAbility* Candidate = Skills->FindAbility(AttackIds[Index]);
				if (!Candidate || Candidate->GetAIUseRange() <= 0)
					continue;
				if (!Ability)
					Ability = Candidate;
				if (Distance <= Candidate->GetAIUseRange() * 0.85f && Skills->GetCooldownRemaining(Candidate->GetAbilityId()) <= 0)
				{
					Ability = Candidate;
					SelectedIndex = Index;
					break;
				}
			}
			if (!Ability)
				return false;
		}
		const float Range = Ability->GetAIUseRange();
		// 시야 인지와 총구 높이의 발사 경로는 다를 수 있다. 엄폐로 막히면 정지 사거리 안에서도 접근한다.
		const bool bClearShot = WCombatQueries::HasClearSkillPath(Agent, Target->GetTargetLocation(Agent), Target);
		if (Distance > Range * 0.85f || !bClearShot)
			return RequestMoveToTarget(Target, bClearShot ? Range * 0.75f : 0.0f);

		StopMovement();
		MoveTarget.Reset();
		if (Skills->GetCooldownRemaining(Ability->GetAbilityId()) > 0.0f)
		{
			return true;
		}

		if (RequestAttack(Agent, Target, Ability) && SelectedIndex != INDEX_NONE)
		{
			NextAttackIndex = (SelectedIndex + 1) % AttackIds.Num();
		}
		return true;
	}
	if (Action == EWAIAction::FollowLeader)
	{
		AActor* Leader = GetBlackboardComponent() ? Cast<AActor>(GetBlackboardComponent()->GetValueAsObject(TEXT("FollowLeader"))) : nullptr;
		const auto* Team = IsValid(Leader) ? Leader->FindComponentByClass<UWCombatTeamComponent>() : nullptr;
		const auto* Mine = Agent->FindComponentByClass<UWCombatTeamComponent>();
		const auto* Health = IsValid(Leader) ? Leader->FindComponentByClass<UWHealthComponent>() : nullptr;

		if (!Team || Team->TeamId != Mine->TeamId || !Health || Health->IsDead())
			return false;

		const float Distance = Agent->GetProfile()->FollowDistance;

		if (Agent->GetDistanceTo(Leader) > Distance + 40)
			return RequestMoveToTarget(Leader, Distance);

		StopMovement();
		MoveTarget.Reset();
		return true;
	}
	StopMovement();
	MoveTarget.Reset();
	return true;
}
