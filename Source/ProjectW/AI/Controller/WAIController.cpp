// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "ProjectW/AI/Data/WAIAgentProfile.h"
#include "ProjectW/AI/Tasks/BTTask_WAction.h"
#include "ProjectW/Actors/AI/WAICharacter.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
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

	// 동일 Controller가 몬스터와 NPC 모두 프로필의 시야·관계·트리를 사용한다.
	SetGenericTeamId(FGenericTeamId(Profile->TeamId));
	Sight->SightRadius = FMath::Max(100.0f, Profile->SightRadius);
	Sight->LoseSightRadius = Sight->SightRadius + 200;
	Sight->PeripheralVisionAngleDegrees = FMath::Clamp(Profile->SightHalfAngle, 0.0f, 180.0f);
	Senses->ConfigureSense(*Sight);
	Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), true);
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
	Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
	Senses->ForgetAll();

	if (BrainComponent)
		BrainComponent->StopLogic(TEXT("Agent disabled or dead"));

	if (GetBlackboardComponent())
		GetBlackboardComponent()->ClearValue(TEXT("HostileTarget"));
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

	if (Action == EWAIAction::EngageHostile)
	{
		AActor* Target = RefreshHostileTarget();

		if (!Target)
			return false;

		auto* Skills = Agent->FindComponentByClass<UWSkillComponent>();
		const UWAbility* Basic = Skills->GetEquippedAbility(EWAbilitySlot::BasicAttack);
		const UWAbility* Special = Skills->GetEquippedAbility(EWAbilitySlot::SpecialAttack);
		// 슬롯 외 공격을 포함해 한 실행이 예고·연사·장판 유지 중이면 새 공격을 요청하지 않는다.
		if (Skills->HasActiveAbility())
		{
			StopMovement();
			return true;
		}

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

		FWAbilityContext Request;
		Request.TargetActor = Target;
		const float Hold = Agent->GetProfile()->SkillHoldSeconds;
		Request.MaxHoldSeconds = FMath::IsFinite(Hold) ? FMath::Max(0.1f, Hold) : 1.5f;
		Request.AimDirection = (Target->GetActorLocation() - Agent->GetActorLocation()).GetSafeNormal2D();
		if (Request.AimDirection.IsNearlyZero())
		{
			Request.AimDirection = Agent->GetActorForwardVector();
		}
		else
		{
			Agent->SetActorRotation(Request.AimDirection.Rotation());
		}
		const FWAbilityRequestResult Result = Skills->TryActivateAbility(Ability->GetAbilityId(), Request);
		if (Result.IsAccepted() && SelectedIndex != INDEX_NONE)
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
