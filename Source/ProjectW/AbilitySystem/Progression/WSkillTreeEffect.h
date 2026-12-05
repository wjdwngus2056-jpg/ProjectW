// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WSkillTreeEffect.generated.h"

class UWAbility;

/** 습득 정의에서 매번 계산한다. 기본 스킬·강화석 수치나 실행 중 설정을 덮어쓰지 않는다. */
struct PROJECTW_API FWSkillTreeBenefits
{
	TMap<FName, TSubclassOf<UWAbility>> AbilitiesByNode;
	float FirstAidBonus = 0;
	int32 CurrencyBonusBasisPoints = 0;
};

/** 교체 가능한 효과 정의. 공유 에셋에 플레이어 상태를 기록하지 않는다. */
UCLASS(Abstract, BlueprintType)
class PROJECTW_API UWSkillTreeEffect : public UDataAsset
{
	GENERATED_BODY()

public:
	virtual bool Validate(FString& Error) const PURE_VIRTUAL(UWSkillTreeEffect::Validate, return false;);
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const PURE_VIRTUAL(UWSkillTreeEffect::Accumulate, );
};

/** Ability의 실제 실행은 기존 자식 클래스와 슬롯 요청 경로를 사용한다. */
UCLASS()
class PROJECTW_API UWLearnAbilityEffect : public UWSkillTreeEffect
{
	GENERATED_BODY()

public:
	virtual bool Validate(FString& Error) const override;
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const override;

	UPROPERTY(EditAnywhere, Category="SkillTree")
	TSubclassOf<UWAbility> AbilityClass;
};

/** 실제 응급처치 실행에 적용하는 패시브다. 경험치·드롭 등 미구현 효과를 흉내내지 않는다. */
UCLASS()
class PROJECTW_API UWFirstAidBonusEffect : public UWSkillTreeEffect
{
	GENERATED_BODY()

public:
	virtual bool Validate(FString& Error) const override;
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const override;

	UPROPERTY(EditAnywhere, Category="SkillTree", meta=(ClampMin="0"))
	float HealingBonus = 0;
};

/** 병법의 현재 연동 대상은 성공 미션 재화뿐이다. 100bp=1%, 최종 배율은 기획 데이터다. */
UCLASS()
class PROJECTW_API UWMissionCurrencyBonusEffect : public UWSkillTreeEffect
{
	GENERATED_BODY()

public:
	virtual bool Validate(FString& Error) const override;
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const override;

	UPROPERTY(EditAnywhere, Category="SkillTree", meta=(ClampMin="0", ClampMax="10000"))
	int32 BonusBasisPoints = 0;
};
