// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WSpellVariantDefinition.h"
#include "WSpellUpgradeDefinition.h"
#include "WMissionVariantComponent.generated.h"

class AWSpellVariantPickup;
DECLARE_MULTICAST_DELEGATE(FWVariantSelectionChanged);

/** Pawn별 현재 시도의 선택 기회·고정 후보·선택 영수증을 소유한다. 저장 데이터와 분리한다. */
UCLASS(ClassGroup = (Ability), meta = (BlueprintSpawnableComponent))
class PROJECTW_API UWMissionVariantComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void BeginMission(FGuid AttemptId, FName MissionId);
	void EndMission();
	bool Open(AWSpellVariantPickup* Source);
	void Close();
	bool TryChoose(FGuid ExpectedReward, FName VariantId);
	bool CanInteract(const AWSpellVariantPickup* Source) const;
	AWSpellVariantPickup* GetOpenReward() const;
	TArray<FName> GetCandidates() const;
	const FWSpellVariantDefinition* FindDefinition(FName Id) const;
	bool GetDisplay(FName Id, FWSpellVariantDefinition& Out) const;
	bool IsUpgradeReward() const { return bUpgradeReward; }
	FWVariantSelectionChanged OnChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SpawnOffer(bool bUpgrade);
	bool IsEligible(FName Id, bool bUpgrade) const;
	TArray<FName> GetEligibleCandidates(bool bUpgrade) const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Definitions;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Upgrades;

	TWeakObjectPtr<AWSpellVariantPickup> Reward;
	TArray<FName> Candidates;
	/** 초회/후속 기회는 독립적으로 남는다. 열려 있는 메뉴 종류만 bUpgradeReward로 구분한다. */
	TWeakObjectPtr<AWSpellVariantPickup> UpgradeReward;
	TArray<FName> UpgradeCandidates;
	FGuid Attempt;
	FName CurrentMission;
	FVector MissionStart;
	bool bUpgradeReward = false;
	bool bOpen = false;
	bool bChoosing = false;
};
