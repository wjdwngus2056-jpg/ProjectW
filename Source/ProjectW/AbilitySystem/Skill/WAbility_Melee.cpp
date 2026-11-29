// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_Melee.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_WSkill_Type_Melee, "Skill.Type.Melee");

UWAbility_Melee::UWAbility_Melee()
{
	AbilityId = TEXT("PrototypeMelee");
	AbilityTags.AddTag(TAG_WSkill_Type_Melee);
	BaseCooldownSeconds = 1.4f;
}

bool UWAbility_Melee::CanActivateCustom(const FWAbilityContext& Context) const
{
	const AActor* Owner = GetAbilityOwner();
	const AActor* Target = Context.TargetActor.Get();
	return IsValid(Owner) && WCombatQueries::IsLivingHostile(Owner, Target) &&
		FMath::IsFinite(Damage) && Damage > 0 && FMath::IsFinite(Reach) && Reach > 0 &&
		FMath::IsFinite(WindupSeconds) && WindupSeconds >= 0.1f &&
		FVector::DistSquared(Owner->GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(Reach) &&
		WCombatQueries::HasClearPath(Owner, Target->GetActorLocation(), Target);
}

void UWAbility_Melee::OnActivate(const FWAbilityContext& Context)
{
	// 테스트용 예고 부채꼴. 예고 뒤 방향을 갱신하지 않아 이동으로 피할 수 있다.
	AActor* Owner = GetAbilityOwner();
	DrawDebugCone(GetWorld(), Owner->GetActorLocation(), Context.AimDirection, Reach,
		PI / 3, PI / 12, 16, FColor::Orange, false, WindupSeconds, 0, 2);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateUObject(this, &ThisClass::Strike, Context), WindupSeconds, false);
}

void UWAbility_Melee::Strike(FWAbilityContext Context)
{
	// 실행 ID와 생존·거리·벽을 커밋에서 다시 검증하고 예고 방향 안에 남은 대상만 한 번 타격한다.
	AActor* Owner = GetAbilityOwner();
	AActor* Target = Context.TargetActor.Get();

	if (!IsValid(Owner) || !IsValid(Target))
	{
		CancelAbility(Context.ExecutionId);
		return;
	}

	const FVector Offset = Target->GetActorLocation() - Owner->GetActorLocation();
	if (FVector::DotProduct(Offset.GetSafeNormal2D(), Context.AimDirection.GetSafeNormal2D()) < 0.5f)
	{
		// 빗나간 공격도 예고를 소비했으므로 정상 커밋 후 쿨다운으로 전환한다.
		if (CommitAbility(Context.ExecutionId))
			EndAbility(Context.ExecutionId);

		return;
	}
	if (!CommitAbility(Context.ExecutionId))
		return;

	const auto* Pawn = Cast<APawn>(Owner);
	UGameplayStatics::ApplyDamage(Target, Damage, Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
	DrawDebugLine(GetWorld(), Owner->GetActorLocation(), Target->GetActorLocation(), FColor::Red, false, 0.2f, 0, 4);
	EndAbility(Context.ExecutionId);
}
