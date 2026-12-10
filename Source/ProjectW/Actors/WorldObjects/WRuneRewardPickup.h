// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "GameFramework/Actor.h"
#include "ProjectW/Actors/Interfaces/WInteractable.h"
#include "ProjectW/Items/Rewards/WRuneDropProfile.h"
#include "WRuneRewardPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UWRuneRewardSession;
struct FWMissionStatus;

enum class EWRuneClaimResult : uint8 { Accepted, InventoryFull, Unavailable };

/** 한 시도의 고정 후보와 지급 영수증을 소유하는 상호작용 지점. 접촉만으로 지급하지 않는다. */
UCLASS(Blueprintable)
class PROJECTW_API AWRuneRewardPickup : public AActor, public IWInteractable
{
	GENERATED_BODY()

public:
	AWRuneRewardPickup();
	bool InitializeReward(const FWRuneDropProfile& Profile, FGuid Attempt, int32 Seed);
	virtual bool CanInteract(AActor* Interactor) const override;
	virtual bool TryInteract(AActor* Interactor) override;
	virtual FText GetInteractionText(AActor* Interactor) const override;
	/** 현재 세션·시도·후보를 재검증하고 기존 지급 API 성공 후에만 소진한다. */
	EWRuneClaimResult TryClaim(UWRuneRewardSession* Requester, FGuid ExpectedReward, FName RuneId);
	const TArray<FName>& GetCandidates() const { return Candidates; }
	const FWResolvedItemDefinition* FindDefinition(FName Id) const { return Catalog.Find(Id); }
	FGuid GetRewardId() const { return RewardId; }
	bool IsConsumed() const { return bConsumed; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(EditAnywhere, Category="Reward")
	FText InteractionText;

	UPROPERTY(VisibleAnywhere, Category="Reward")
	TObjectPtr<USphereComponent> InteractionBounds;

	UPROPERTY(VisibleAnywhere, Category="Reward")
	TObjectPtr<UStaticMeshComponent> Stone;

	UPROPERTY(VisibleAnywhere, Category="Reward")
	TObjectPtr<UPointLightComponent> Glow;

private:
	void MissionChanged(const FWMissionStatus& Status);
	bool IsMissionActive() const;
	FWItemCatalog Catalog;
	TArray<FName> Candidates;
	FGuid AttemptId;
	FGuid RewardId;
	bool bConsumed = false;
	bool bGrantInProgress = false;
	TWeakObjectPtr<UWRuneRewardSession> OpenSession;
};
