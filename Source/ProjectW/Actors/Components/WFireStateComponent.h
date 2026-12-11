// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "ProjectW/Actors/Fire/WFirePropagation.h"
#include "WFireStateComponent.generated.h"


class UPrimitiveComponent;

/** 이전 저장본의 편집값을 읽는 이관 전용 타입. 런타임 상태와 변경 API를 갖지 않는다. */
UCLASS(ClassGroup = (Deprecated))
class PROJECTW_API UWFireStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWFireStateComponent();

	/** 같은 Actor 안의 가연성 메시 부위다. 비워두면 기존 단일 표면 Actor와 호환한다. */
	UPROPERTY(EditAnywhere, Category = "Fire|Surface", meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.PrimitiveComponent"))
	FComponentReference SurfaceComponent;

	bool HasExplicitSurface() const;
	UPrimitiveComponent* GetSurfacePrimitive() const;
	FBox GetSurfaceBounds() const;

	/** 완전히 진압된 최초 전이부터 발화를 거부하는 시간. 이미 꺼진 표면에 물을 맞혀 연장하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.0"))
	float ReignitionDelay = 5;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float MaximumIntensity = 100;

	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "1.0"))
	float MaximumBurnResistance = 120;

	/** 화염이 남아 있는 시간에만 내구도를 소모한다. 꺼지거나 재발화해도 남은 값은 복구하지 않는다. */
	UPROPERTY(EditAnywhere, Category = "Fire", meta = (ClampMin = "0.1"))
	float BurnResistanceLossPerSecond = 1;

	UPROPERTY(EditAnywhere, Category = "Fire")
	bool bStartsBurning = false;

	UPROPERTY(EditAnywhere, Category = "Fire")
	FGameplayTag RequiredSuppressionTag;

	UPROPERTY(EditAnywhere, Category = "Fire")
	FWFireSpreadSettings SpreadSettings;

};
