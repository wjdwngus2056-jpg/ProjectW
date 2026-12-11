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
	float FocusGainPerSecond = 0;
	float FocusMaximumBonus = 0;
	float WetGroundSeconds = 0;
	float RescueSpeedBonus = 0;
	float RescueSpeedSeconds = 0;
	float RecoveryReduction = 0;
	float ComboDamageBonus = 0;
	float ComboWindowSeconds = 0;
};

/** 교체 가능한 효과 정의. 공유 에셋에 플레이어 상태를 기록하지 않는다. */
UCLASS(Abstract, BlueprintType)
class PROJECTW_API UWSkillTreeEffect : public UDataAsset
{
	GENERATED_BODY()

public:
	// 훈련 정의가 액티브 학습을 거부할 때 사용하는 효과 계약이다.
	virtual bool IsPassive() const { return false; }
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
	virtual bool IsPassive() const override { return true; }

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
	virtual bool IsPassive() const override { return true; }

	virtual bool Validate(FString& Error) const override;
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const override;

	UPROPERTY(EditAnywhere, Category="SkillTree", meta=(ClampMin="0", ClampMax="10000"))
	int32 BonusBasisPoints = 0;
};

/** 실제 수신 경로가 있는 영구 패시브만 열거한다. 강화석 인벤토리와 수명을 공유하지 않는다. */
UENUM()
enum class EWTrainingBenefit : uint8
{
	WaterFocus,
	WetGround,
	RescueSpeed,
	MeleeRecovery,
	MeleeCombo
};

UCLASS()
class PROJECTW_API UWTrainingBonusEffect : public UWSkillTreeEffect
{
	GENERATED_BODY()

public:
	virtual bool IsPassive() const override { return true; }

	virtual bool Validate(FString& Error) const override;
	virtual void Accumulate(FName NodeId, FWSkillTreeBenefits& Benefits) const override;

	UPROPERTY(EditAnywhere, Category="SkillTree")
	EWTrainingBenefit Benefit = EWTrainingBenefit::WaterFocus;

	/** 물길/이속/회복 단축/연격은 비율, 젖은 터는 추가 초다. */
	UPROPERTY(EditAnywhere, Category="SkillTree", meta=(ClampMin="0", ClampMax="10"))
	float Magnitude = 0;

	/** 물길은 최대 추가 비율, 구조·연격은 유지 시간이다. */
	UPROPERTY(EditAnywhere, Category="SkillTree", meta=(ClampMin="0", ClampMax="60"))
	float LimitOrSeconds = 0;
};
