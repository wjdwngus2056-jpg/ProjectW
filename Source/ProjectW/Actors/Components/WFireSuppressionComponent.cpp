// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireSuppressionComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"
#include "ProjectW/Actors/WorldObjects/WFireSource.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"

UWFireSuppressionComponent::UWFireSuppressionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UWFireSuppressionComponent::CanUse() const
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	const auto* Health = Pawn ? Pawn->FindComponentByClass<UWHealthComponent>() : nullptr;
	if (!IsValid(Pawn) || !Pawn->IsPlayerControlled() || !Pawn->InputEnabled() || !Health || Health->IsDead() ||
		!FMath::IsFinite(Range) || Range <= 0 ||
		!FMath::IsFinite(SuppressionPerSecond) || SuppressionPerSecond <= 0)
		return false;

	// 진행 중인 전투 실행과 동시 진압은 거부한다. 공격 요청 측에서도 먼저 도구를 중단한다.
	if (const auto* Skills = Pawn->FindComponentByClass<UWSkillComponent>())
	{
		for (auto Slot : { EWAbilitySlot::BasicAttack, EWAbilitySlot::SpecialAttack })
		{
			const UWAbility* Ability = Skills->GetEquippedAbility(Slot);
			if (Ability && Ability->GetState() != EWAbilityState::Idle)
				return false;
		}
	}
	return true;
}

void UWFireSuppressionComponent::BeginUse(const FVector& Direction)
{
	if (!CanUse())
		return;

	bUseRequested = true;
	UpdateAim(Direction);
	SetComponentTickEnabled(bUseRequested);
}

void UWFireSuppressionComponent::UpdateAim(const FVector& Direction)
{
	if (Direction.ContainsNaN() || Direction.IsNearlyZero())
	{
		StopUse();
		return;
	}
	AimDirection = Direction.GetSafeNormal2D();
}

FVector UWFireSuppressionComponent::GetTraceStart() const
{
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

AWFireSource* UWFireSuppressionComponent::GetCurrentTarget() const
{
	return CurrentTarget.Get();
}

void UWFireSuppressionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	CurrentTarget.Reset();
	if (!bUseRequested || !CanUse())
	{
		StopUse();
		return;
	}

	// 첫 Visibility 충돌만 사용하여 벽 뒤·사거리 밖의 화재에는 적용하지 않는다.
	const FVector Start = GetTraceStart();
	TraceEnd = Start + AimDirection * Range;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FireSuppression), false, GetOwner());
	GetWorld()->LineTraceSingleByChannel(Hit, Start, TraceEnd, ECC_Visibility, Query);
	if (Hit.bBlockingHit)
		TraceEnd = Hit.ImpactPoint;

	auto* Target = Cast<AWFireSource>(Hit.GetActor());
	if (!Target || !Target->CanSuppress())
		return;

	// 실제 경과 시간만 누적한다. 키 해제·이탈 중에는 대상 상태가 그대로 보존된다.
	if (Target->TrySuppress(SuppressionPerSecond * DeltaTime))
	{
		if (Target->IsExtinguished())
			StopUse();
		else
			CurrentTarget = Target;
	}
}

void UWFireSuppressionComponent::StopUse()
{
	bUseRequested = false;
	CurrentTarget.Reset();
	SetComponentTickEnabled(false);
}

void UWFireSuppressionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 월드 전환·소유자 제거에서 유지 입력 상태가 남지 않게 정리한다.
	StopUse();
	Super::EndPlay(EndPlayReason);
}
