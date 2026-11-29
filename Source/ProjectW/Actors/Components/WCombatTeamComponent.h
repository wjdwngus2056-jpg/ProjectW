// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WCombatTeamComponent.generated.h"

/** 피아 관계의 소유자. AI의 대상 선택과 피해 승인에서 같은 정의를 조회한다. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTW_API UWCombatTeamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWCombatTeamComponent();

	UPROPERTY(EditAnywhere, Category="Combat")
	uint8 TeamId = 1;

	UPROPERTY(EditAnywhere, Category="Combat")
	TArray<uint8> HostileTeamIds = { 2 };

	/** 양쪽 관계가 명시된 같은 월드 대상만 적으로 판단한다. 중립 대상은 피해를 받지 않는다. */
	static bool AreHostile(const AActor* Source, const AActor* Target);
};
