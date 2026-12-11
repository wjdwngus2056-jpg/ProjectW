// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace WStatusTest
{
	// 기존 좁은 계약 검사의 준비 코드만 공유한다. 실제 판정은 공용 상태를 사용한다.
	inline UWStatusPart* AddFirePart(AActor* Actor)
	{
		auto* Status = Actor->FindComponentByClass<UWStatusEffectComponent>();
		if (!Status)
		{
			Status = NewObject<UWStatusEffectComponent>(Actor);
			Status->Parts.Empty();
			Actor->AddInstanceComponent(Status);
			Status->RegisterComponent();
		}
		if (auto* Body = Status->FindPart(TEXT("Body")))
		{
			Body->bCombustible = true;
			Body->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
			return Body;
		}
		auto* Part = NewObject<UWStatusPart>(Status);
		Part->PartId = FName(*FString::Printf(TEXT("TestPart%d"), Status->Parts.Num()));
		Part->bWholeBody = true;
		Part->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
		Status->Parts.Add(Part);
		return Part;
	}
}
#endif
