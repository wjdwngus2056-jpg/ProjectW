// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbilityHitEffect.h"
#include "WCombatQueries.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Components/WCombatTeamComponent.h"
#include "ProjectW/Actors/Components/WStatusPart.h"
#include "Components/PrimitiveComponent.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"

#if ENABLE_DRAW_DEBUG
namespace
{
	TAutoConsoleVariable<int32> CVarWDebugHitEffects(
		TEXT("w.Combat.DebugHitEffects"), 1,
		TEXT("개발용 명중 효과 표시. 0=끄기, 1=켜기(테스트 기본). 청록=실제 범위, 녹색=가림 통과, 빨강=가림 거부, 파랑=범위 진압, 주황 점=둔화 적용."), ECVF_Cheat);

	constexpr float HitEffectDebugLifetime = 0.8f;
}
#endif

bool FWAbilityHitEffect::IsValid() const
{
	return !EffectId.IsNone() && Kind <= EWAbilityHitEffect::StatusContact &&
		FMath::IsFinite(Magnitude) && Magnitude > 0 && Magnitude <= 1000000 &&
		FMath::IsFinite(ContactInterval) && ContactInterval >= 0.1f && ContactInterval <= 10 &&
		(Kind == EWAbilityHitEffect::SplashDamage ? FMath::IsFinite(Radius) && Radius > 0 && Radius <= 2000 &&
		FMath::IsFinite(SuppressionScale) && SuppressionScale >= 0 && SuppressionScale <= 10 :
		(Kind == EWAbilityHitEffect::StatusContact ? !ContactTags.IsEmpty() :
		Magnitude < 1 && FMath::IsFinite(Duration) && Duration > 0 && Duration <= 60));
}

void WAbilityHitEffects::Apply(AActor* Source, const FHitResult& Hit, const FWAbilityHitEffect& Effect,
	const FImpactContext& Impact, float DamageScale)
{
	if (!IsValid(Source) || !Source->GetWorld() || !Hit.bBlockingHit || !Effect.IsValid() ||
		!FMath::IsFinite(Impact.Suppression) || Impact.Suppression < 0 || !FMath::IsFinite(DamageScale) || DamageScale <= 0)
		return;
	AActor* Primary = Hit.GetActor();
	if (Effect.Kind == EWAbilityHitEffect::StatusContact)
	{
		// 환경 표면과 적의 실제 충돌체만 전달한다. 아군은 전투 접촉의 대상이 아니다.
		if (Primary && (!Primary->FindComponentByClass<UWCombatTeamComponent>() || WCombatQueries::IsLivingHostile(Source, Primary)))
			if (auto* Status = Primary->FindComponentByClass<UWStatusEffectComponent>())
				Status->ApplyContact(Hit.GetComponent(), Effect.ContactTags, Effect.Magnitude * DamageScale, Source);
		return;
	}
	if (Effect.Kind == EWAbilityHitEffect::MovementSlow)
	{
		if (!Impact.bEnemyHit || !WCombatQueries::IsLivingHostile(Source, Primary) || !Cast<ACharacter>(Primary) ||
			!Cast<UWStatusCharacterMovement>(Cast<ACharacter>(Primary)->GetCharacterMovement()))
			return;
		auto* Status = Primary->FindComponentByClass<UWStatusEffectComponent>();
		if (!Status)
			return;
		if (Status->RefreshSlow(Source, Effect.EffectId, Effect.Magnitude, Effect.Duration))
		{
#if ENABLE_DRAW_DEBUG
			// 둔화는 단일 대상이다. 구형 범위로 오인하지 않도록 적용점만 남긴다.
			if (CVarWDebugHitEffects.GetValueOnGameThread() != 0)
				DrawDebugPoint(Source->GetWorld(), Primary->GetActorLocation(), 18, FColor::Orange, false, HitEffectDebugLifetime);
#endif
			WAbilityCue::PlayBurst(Source, Effect.Cue, Hit.ImpactPoint, FRotator::ZeroRotator);
		}
		return;
	}

	// 피해와 진압은 같은 실제 명중점·반경을 사용하고 각자의 중복 단위를 지킨다.
	const FVector Center = Hit.ImpactPoint;
	if (Center.ContainsNaN())
		return;
#if ENABLE_DRAW_DEBUG
	// 실제 질의와 같은 중심·반경을 사용한다. 채널링도 확정된 효과 간격에만 표시한다.
	const bool bDrawEffect = CVarWDebugHitEffects.GetValueOnGameThread() != 0;
	if (bDrawEffect)
	{
		DrawDebugSphere(Source->GetWorld(), Center, Effect.Radius, 48, FColor::Cyan, false, HitEffectDebugLifetime, 0, 2);
		DrawDebugPoint(Source->GetWorld(), Center, 12, FColor::Yellow, false, HitEffectDebugLifetime);
	}
#endif
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Source->GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(Effect.Radius), FCollisionQueryParams(SCENE_QUERY_STAT(WUpgradeSplash), false, Source));
	TSet<AActor*> Visited;
	TSet<UWStatusPart*> AppliedSurfaces;
	const auto* DirectFire = UWStatusPart::FindForSurface(Hit.GetComponent());
	const FVector SurfaceOrigin = Center + Hit.ImpactNormal.GetSafeNormal() * 3;
	TArray<AActor*> Ignored;
	WCombatQueries::GetSkillIgnoredActors(Source, Ignored);
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(WUpgradeSplashSight), false, Source);
	Sight.AddIgnoredActors(Ignored);
	Sight.AddIgnoredActor(Primary);
	const auto* Pawn = Cast<APawn>(Source);
	for (const auto& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		UPrimitiveComponent* Surface = Overlap.GetComponent();
		auto* Fire = UWStatusPart::FindForSurface(Surface);
		if (Fire && Fire != DirectFire && !AppliedSurfaces.Contains(Fire) &&
			Impact.Suppression > 0 && Effect.SuppressionScale > 0)
		{
			AppliedSurfaces.Add(Fire);
			// 긴 메시도 Actor 중심이 아니라 범위에 닿은 가까운 표면을 검사한다.
			FVector End = Surface->Bounds.GetBox().GetClosestPointTo(Center);
			FVector Closest;
			if (Surface->GetClosestPointOnCollision(Center, Closest) > 0)
				End = Closest;
			if (FVector::DistSquared(Center, End) <= FMath::Square(Effect.Radius))
			{
				FCollisionQueryParams FireSight(SCENE_QUERY_STAT(WUpgradeFireSight), false, Source);
				FireSight.AddIgnoredActors(Ignored);
				if (Impact.bEnemyHit)
					FireSight.AddIgnoredActor(Primary);
				FHitResult Block;
				// 같은 건물의 다른 부위와 불연 벽은 무시하지 않는다.
				const bool bBlocked = Source->GetWorld()->LineTraceSingleByChannel(Block, SurfaceOrigin, End,
					WCollisionChannels::SkillProjectile, FireSight, FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) &&
					Block.GetComponent() != Surface;
				const float Applied = bBlocked ? 0 : Fire->TryApplySkillSuppression(Impact.SkillTags,
					Impact.Suppression * Effect.SuppressionScale * DamageScale);
#if ENABLE_DRAW_DEBUG
				if (bDrawEffect && (bBlocked || Applied > 0))
					DrawDebugLine(Source->GetWorld(), SurfaceOrigin, End, bBlocked ? FColor::Red : FColor::Blue,
						false, HitEffectDebugLifetime, 0, 2);
#endif
			}
		}
		// 환경 명중의 진압 허용으로 기존 적 명중 전용 피해 규칙을 넓히지 않는다.
		if (!Impact.bEnemyHit || !UWCombatTeamComponent::AreHostile(Source, Primary) ||
			Target == Primary || Visited.Contains(Target) || !WCombatQueries::IsLivingHostile(Source, Target))
			continue;
		Visited.Add(Target);
		FHitResult Block;
		if (Source->GetWorld()->LineTraceSingleByChannel(Block, Center, Target->GetActorLocation(),
			WCollisionChannels::SkillProjectile, Sight, FCollisionResponseParams(WCollisionChannels::SkillHitResponses())) && Block.GetActor() != Target)
		{
#if ENABLE_DRAW_DEBUG
			if (bDrawEffect)
			{
				DrawDebugLine(Source->GetWorld(), Center, Target->GetActorLocation(), FColor::Red, false, HitEffectDebugLifetime, 0, 2);
				DrawDebugPoint(Source->GetWorld(), Block.ImpactPoint, 12, FColor::Red, false, HitEffectDebugLifetime);
			}
#endif
			continue;
		}
#if ENABLE_DRAW_DEBUG
		if (bDrawEffect)
			DrawDebugLine(Source->GetWorld(), Center, Target->GetActorLocation(), FColor::Green, false, HitEffectDebugLifetime, 0, 2);
#endif
		// 일반 피해만 전달한다. 범위의 2차 피해는 새 명중 효과를 발생시키지 않는다.
		UGameplayStatics::ApplyDamage(Target, Effect.Magnitude * DamageScale, Pawn ? Pawn->GetController() : nullptr, Source, nullptr);
	}
	WAbilityCue::PlayBurst(Source, Effect.Cue, Center, FRotator::ZeroRotator);
}

void WAbilityHitEffects::ClearSource(AActor* Source)
{
	if (!Source || !Source->GetWorld())
		return;
	for (TActorIterator<ACharacter> It(Source->GetWorld()); It; ++It)
		if (auto* Status = It->FindComponentByClass<UWStatusEffectComponent>())
			Status->RemoveSource(Source);
}
