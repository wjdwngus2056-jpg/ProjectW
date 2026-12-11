// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireStateComponent.h"
#include "Components/PrimitiveComponent.h"
#include "ProjectW/AbilitySystem/Combat/WSkillElementTags.h"

UWFireStateComponent::UWFireStateComponent()
{
	// 저장 이관 도구만 읽는다. 재생 중에는 Tick이나 상태 작성 경로가 없다.
	PrimaryComponentTick.bCanEverTick = false;
	RequiredSuppressionTag = WSkillElementTags::Water;
}

bool UWFireStateComponent::HasExplicitSurface() const
{
	return !SurfaceComponent.ComponentProperty.IsNone() || !SurfaceComponent.PathToComponent.IsEmpty() ||
		SurfaceComponent.OverrideComponent.IsValid() || SurfaceComponent.OtherActor.IsValid();
}

UPrimitiveComponent* UWFireStateComponent::GetSurfacePrimitive() const
{
	auto* Surface = Cast<UPrimitiveComponent>(SurfaceComponent.GetComponent(GetOwner()));
	return IsValid(Surface) && Surface->GetOwner() == GetOwner() ? Surface : nullptr;
}

FBox UWFireStateComponent::GetSurfaceBounds() const
{
	if (const auto* Surface = GetSurfacePrimitive())
		return Surface->Bounds.GetBox();
	const FVector Origin = GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
	return FBox(Origin, Origin);
}
