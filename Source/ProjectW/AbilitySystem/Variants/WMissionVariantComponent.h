// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "Components/ActorComponent.h"
#include "WSpellVariantDefinition.h"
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
	const TArray<FName>& GetCandidates() const { return Candidates; }
	const FWSpellVariantDefinition* FindDefinition(FName Id) const;
	FWVariantSelectionChanged OnChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Definitions;

	TWeakObjectPtr<AWSpellVariantPickup> Reward;
	TArray<FName> Candidates;
	FGuid Attempt;
	FName SelectedVariant;
	bool bOpen = false;
	bool bChoosing = false;
};
