// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WCharacterAnimationAssetBuilder.generated.h"

class UAnimSequence;
class UAnimBlueprint;
class UBlendSpace;

/** 에디터에서만 소방군의 제자리 클립과 기존 AnimBP·Blend Space를 구성한다. */
UCLASS()
class PROJECTW_API UWCharacterAnimationAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Hips의 수평 이동·원본 루트 회전만 제거하고 골반 상하 운동과 접지 커브를 보존한다. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Development", meta = (DevelopmentOnly))
	static bool BakeInPlace(UAnimSequence* Target, UAnimSequence* Source);

	/** 입력 배열은 F·FL·LL·BL·B·BR·RR·FR 순서다. 원본 클립은 수정하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Development", meta = (DevelopmentOnly))
	static bool ConfigureLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* BlendSpace, UAnimSequence* Idle,
		const TArray<UAnimSequence*>& Walk, const TArray<UAnimSequence*>& Run,
		const TArray<float>& WalkRates, const TArray<float>& RunRates, float WalkSpeed, float RunSpeed);

	/** AnimGraph의 최종 포즈에 에디터에서 편집 가능한 상체 조준 노드를 연결한다. */
	UFUNCTION(BlueprintCallable, Category = "Animation|Development", meta = (DevelopmentOnly))
	static bool ConfigureStandingAim(UAnimBlueprint* Blueprint, FName SpineBone);
};
