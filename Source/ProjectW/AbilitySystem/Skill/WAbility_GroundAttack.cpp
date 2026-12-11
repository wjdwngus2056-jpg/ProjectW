// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbility_GroundAttack.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "ProjectW/AbilitySystem/Combat/WCombatQueries.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"
#include "ProjectW/AbilitySystem/Presentation/WAbilityCue.h"
#include "ProjectW/Actors/Fire/WTemporaryFireTile.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

bool UWAbility_GroundAttack::CanActivateCustom(const FWAbilityContext& Context) const
{
	return IsValid(GetAbilityOwner()) && FMath::IsFinite(WindupSeconds) && WindupSeconds > 0 &&
		FMath::IsFinite(UseRange) && UseRange > 0 && FMath::IsFinite(Damage) && Damage >= 0 &&
		FMath::IsFinite(CenterForwardOffset);
}

void UWAbility_GroundAttack::OnActivate(const FWAbilityContext& Context)
{
	AActor* Owner = GetAbilityOwner();
	Footprint.Origin = Owner->GetActorLocation() + Context.AimDirection.GetSafeNormal2D() * CenterForwardOffset;
	Footprint.Rotation = FRotator(0, Context.AimDirection.Rotation().Yaw, 0);
	// 예고와 타일/피해는 준비 때 확정한 지면을 공유한다. 시전자가 이동해도 중심을 바꾸지 않는다.
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WGroundAttack), false, Owner);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Footprint.Origin + FVector(0, 0, 100),
		Footprint.Origin - FVector(0, 0, 500), Objects, Params))
	{
		Footprint.Origin.Z = Ground.ImpactPoint.Z + 3;
	}
	FWAttackTelegraph Preview;
	Preview.Footprint = Footprint;
	Preview.ActivatesAt = GetWorld()->GetTimeSeconds() + WindupSeconds;
	Preview.EndsAt = Preview.ActivatesAt + GetActiveDuration();
	ConfigureTelegraph(Preview);
	TelegraphId = BeginAttackTelegraph(Preview);
	if (GetActiveExecutionId() != Context.ExecutionId || GetState() != EWAbilityState::Preparing)
	{
		return;
	}
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer,
		FTimerDelegate::CreateUObject(this, &ThisClass::Trigger, Context.ExecutionId), WindupSeconds, false);
}

void UWAbility_GroundAttack::Trigger(uint64 ExecutionId)
{
	if (ExecutionId != GetActiveExecutionId() || GetState() != EWAbilityState::Preparing || !CommitAbility(ExecutionId))
	{
		return;
	}
	ActivateAttackTelegraph(TelegraphId);
	if (!IsCommittedExecution(ExecutionId))
	{
		return;
	}
	WAbilityCue::PlayBurst(this, ImpactCue, Footprint.Origin, Footprint.Rotation);
	ExecuteAttack(ExecutionId);
}

void UWAbility_GroundAttack::DamageFootprint(float Amount, const TArray<TObjectPtr<AWTemporaryFireTile>>* ActiveTiles)
{
	const uint64 ExecutionId = GetActiveExecutionId();
	AActor* Owner = GetAbilityOwner();
	const auto* Pawn = Cast<APawn>(Owner);
	TArray<FOverlapResult> Hits;
	const FVector Bounds = Footprint.Shape == EWAttackShape::Circle ?
		FVector(Footprint.Extent.X, Footprint.Extent.X, Footprint.Extent.Z) : Footprint.Extent;
	GetWorld()->OverlapMultiByObjectType(Hits, Footprint.Origin, Footprint.Rotation.Quaternion(),
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeBox(Bounds),
		FCollisionQueryParams(SCENE_QUERY_STAT(WGroundAttackDamage), false, Owner));
	TSet<AActor*> Applied;
	for (const FOverlapResult& Hit : Hits)
	{
		// 피해 알림에서 사망/미션 종료로 실행이 취소되면 같은 주기의 나머지 대상도 중단한다.
		if (!IsCommittedExecution(ExecutionId))
			return;
		AActor* Target = Hit.GetActor();
		if (!WCombatQueries::IsLivingHostile(Owner, Target) || Applied.Contains(Target) || !Footprint.ContainsActorCenter(Target->GetActorLocation()))
		{
			continue;
		}
		Applied.Add(Target);
		if (ActiveTiles)
		{
			// 한 대상은 경계에서도 한 칸만 선택한다. 물로 꺼진 칸에는 장판 피해를 주지 않는다.
			const FVector Local = Footprint.Rotation.UnrotateVector(Target->GetActorLocation() - Footprint.Origin);
			const float Cell = Footprint.Extent.X * 2 / 3;
			const int32 X = FMath::Clamp(FMath::FloorToInt((Local.X + Footprint.Extent.X) / Cell), 0, 2);
			const int32 Y = FMath::Clamp(FMath::FloorToInt((Local.Y + Footprint.Extent.Y) / Cell), 0, 2);
			const int32 Index = X * 3 + Y;
			if (!ActiveTiles->IsValidIndex(Index) || !IsValid((*ActiveTiles)[Index]) || (*ActiveTiles)[Index]->IsExtinguished())
			{
				continue;
			}
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(WGroundAttackCover), false, Owner);
		if (ActiveTiles)
		{
			for (const AWTemporaryFireTile* Tile : *ActiveTiles)
				Params.AddIgnoredActor(Tile);
		}
		FHitResult Block;
		if (GetWorld()->LineTraceSingleByChannel(Block, Footprint.Origin + FVector(0, 0, 45),
			Target->GetActorLocation(), ECC_Visibility, Params) && Block.GetActor() != Target)
		{
			continue;
		}
		UGameplayStatics::ApplyDamage(Target, Amount, Pawn ? Pawn->GetController() : nullptr, Owner, nullptr);
	}
}

UWAbility_RadialExplosion::UWAbility_RadialExplosion()
{
	AbilityId = TEXT("FirstBoss.Explosion");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 6;
	AbilityTags.AddTag(WSkillElementTags::Fire);
}

bool UWAbility_RadialExplosion::CanActivateCustom(const FWAbilityContext& Context) const
{
	return Super::CanActivateCustom(Context) && FMath::IsFinite(Radius) && Radius > 0;
}

void UWAbility_RadialExplosion::OnActivate(const FWAbilityContext& Context)
{
	Footprint.Shape = EWAttackShape::Circle;
	Footprint.Extent = FVector(Radius, Radius, 180);
	Super::OnActivate(Context);
}

void UWAbility_RadialExplosion::ExecuteAttack(uint64 ExecutionId)
{
	DamageFootprint(Damage);
	EndAbility(ExecutionId);
}

UWAbility_FireStomp::UWAbility_FireStomp()
{
	AbilityId = TEXT("FirstBoss.FireStomp");
	AllowedSlot = EWAbilitySlot::SpecialAttack;
	BaseCooldownSeconds = 7;
	Damage = 6;
	CenterForwardOffset = 250;
	UseRange = 600;
	AbilityTags.AddTag(WSkillElementTags::Fire);
	TileClass = AWTemporaryFireTile::StaticClass();
}

bool UWAbility_FireStomp::CanActivateCustom(const FWAbilityContext& Context) const
{
	return Super::CanActivateCustom(Context) && TileClass && !TileClass->HasAnyClassFlags(CLASS_Abstract) &&
		FMath::IsFinite(CellSize) && CellSize > 0 && FMath::IsFinite(LifetimeSeconds) && LifetimeSeconds > 0 &&
		FMath::IsFinite(DamageInterval) && DamageInterval >= 0.05f;
}

void UWAbility_FireStomp::OnActivate(const FWAbilityContext& Context)
{
	Footprint.Shape = EWAttackShape::Box;
	Footprint.Extent = FVector(CellSize * 1.5f, CellSize * 1.5f, 180);
	Super::OnActivate(Context);
}

void UWAbility_FireStomp::ExecuteAttack(uint64 ExecutionId)
{
	ExpiresAt = GetWorld()->GetTimeSeconds() + LifetimeSeconds;
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			const FVector Center = Footprint.Origin + Footprint.Rotation.RotateVector(FVector(X * CellSize, Y * CellSize, 0));
			const FTransform Transform(Footprint.Rotation, Center);
			auto* Tile = GetWorld()->SpawnActorDeferred<AWTemporaryFireTile>(TileClass, Transform, GetAbilityOwner(),
				Cast<APawn>(GetAbilityOwner()), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Tile)
			{
				CancelAbility(ExecutionId);
				return;
			}
			Tiles.Add(Tile);
			Tile->Configure(CellSize, LifetimeSeconds);
			Tile->FinishSpawning(Transform);
		}
	}
	for (AWTemporaryFireTile* Tile : Tiles)
		Tile->FindComponentByClass<UWStatusEffectComponent>()->FindPart(TEXT("Body"))->OnAppearanceChanged.AddUObject(this, &ThisClass::RefreshHazardSubAreas);
	RefreshHazardSubAreas();
	if (!IsCommittedExecution(ExecutionId))
		return;
	UE_LOG(LogWSkills, Log, TEXT("FireStomp Created execution=%llu tiles=%d lifetime=%.2f"), ExecutionId, Tiles.Num(), LifetimeSeconds);
	FTimerHandle Expiry, Pulse;
	GetWorld()->GetTimerManager().SetTimer(Expiry, FTimerDelegate::CreateUObject(this, &ThisClass::Expire, ExecutionId), LifetimeSeconds, false);
	GetWorld()->GetTimerManager().SetTimer(Pulse, FTimerDelegate::CreateUObject(this, &ThisClass::DamageTick, ExecutionId), DamageInterval, true);
	DamageTick(ExecutionId);
}

void UWAbility_FireStomp::DamageTick(uint64 ExecutionId)
{
	if (!IsCommittedExecution(ExecutionId))
	{
		return;
	}
	// 같은 프레임에서 피해 타이머가 먼저 깨어나도 만료 시각 이후 피해를 허용하지 않는다.
	if (GetWorld()->GetTimeSeconds() >= ExpiresAt)
	{
		Expire(ExecutionId);
		return;
	}
	DamageFootprint(Damage, &Tiles);
}

void UWAbility_FireStomp::Expire(uint64 ExecutionId)
{
	EndAbility(ExecutionId);
}

void UWAbility_FireStomp::OnEnd(bool bCancelled)
{
	for (AWTemporaryFireTile* Tile : Tiles)
	{
		if (IsValid(Tile))
		{
			Tile->FindComponentByClass<UWStatusEffectComponent>()->FindPart(TEXT("Body"))->OnAppearanceChanged.RemoveAll(this);
			Tile->Destroy();
		}
	}
	UE_LOG(LogWSkills, Log, TEXT("FireStomp Cleared tiles=%d cancelled=%d"), Tiles.Num(), bCancelled);
	Tiles.Empty();
	ExpiresAt = 0;
}

void UWAbility_FireStomp::ConfigureTelegraph(FWAttackTelegraph& Snapshot) const
{
	Snapshot.bUsesSubAreas = true;
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			FWAttackFootprint Cell = Footprint;
			Cell.Origin += Footprint.Rotation.RotateVector(FVector(X * CellSize, Y * CellSize, 0));
			Cell.Extent = FVector(CellSize / 2, CellSize / 2, Footprint.Extent.Z);
			Snapshot.SubAreas.Add(Cell);
		}
	}
}

void UWAbility_FireStomp::RefreshHazardSubAreas()
{
	if (!IsCommittedExecution(GetActiveExecutionId()))
		return;
	TArray<FWAttackFootprint> BurningCells;
	for (const AWTemporaryFireTile* Tile : Tiles)
	{
		if (IsValid(Tile) && !Tile->IsExtinguished())
		{
			FWAttackFootprint Cell = Footprint;
			Cell.Origin = Tile->GetActorLocation();
			Cell.Extent = FVector(CellSize / 2, CellSize / 2, Footprint.Extent.Z);
			BurningCells.Add(Cell);
		}
	}
	// 진압된 칸의 위험 표시도 같은 상태 전이에서 즉시 제거할 수 있도록 값만 전달한다.
	UpdateAttackTelegraphSubAreas(TelegraphId, BurningCells);
}
