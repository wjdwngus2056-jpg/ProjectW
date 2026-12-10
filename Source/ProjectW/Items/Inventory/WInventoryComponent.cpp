// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WInventoryComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"
#include "ProjectW/Items/Crafting/WRuneCrafting.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/Actors/Components/WHealthComponent.h"

DEFINE_LOG_CATEGORY(LogWItems);

UWInventoryComponent::UWInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	OwnerId = FGuid::NewGuid();
	bReady = LoadDefinitions();
}

bool UWInventoryComponent::LoadDefinitions()
{
	const auto* Settings = GetDefault<UWItemSettings>();
	// 작은 정의 테이블은 미션 시작 전에 확보하고 값으로 복사한다. 드롭 중 에셋을 로드하지 않는다.
	const auto* SlotTable = Settings->SlotTable.LoadSynchronous();
	const auto* CircleTable = Settings->CircleTable.LoadSynchronous();
	FString Error;
	if (!Catalog.Load(*Settings, Error))
	{
		UE_LOG(LogWItems, Error, TEXT("Item catalog rejected: %s"), *Error);
		return false;
	}
	if (!SlotTable || SlotTable->GetRowStruct() != FWItemSlotDefinition::StaticStruct() ||
		!CircleTable || CircleTable->GetRowStruct() != FWCircleDefinition::StaticStruct())
	{
		UE_LOG(LogWItems, Warning, TEXT("Item definition tables missing or wrong row types"));
		return false;
	}
	for (FName Id : CircleTable->GetRowNames())
	{
		const auto& Row = *CircleTable->FindRow<FWCircleDefinition>(Id, TEXT("Circles"));
		Circles.Add(Id, Row);
		if (Row.bInitiallyUnlocked)
			UnlockedCircles.Add(Id);
	}
	for (FName Id : SlotTable->GetRowNames())
	{
		const auto& Row = *SlotTable->FindRow<FWItemSlotDefinition>(Id, TEXT("Slots"));
		if ((!Row.bStorage && !Row.SlotType.IsValid()) || (!Row.CircleId.IsNone() && !Circles.Contains(Row.CircleId)))
			return false;
		Slots.Add(Id, Row);
		if (Row.bInitiallyLocked)
			LockedSlots.Add(Id);
	}
	UE_LOG(LogWItems, Log, TEXT("Item catalog ready Definitions=%d (items + four rune tiers)"), Catalog.Num());
	return !Slots.IsEmpty();
}

void UWInventoryComponent::BeginMission(FGuid AttemptId, bool bGrantDevelopmentItems)
{
	if (!bReady || bEnding || !AttemptId.IsValid() || ActiveAttempt == AttemptId)
		return;
	EndMission();
	ActiveAttempt = AttemptId;
	bMissionClosed = false;
	NotifyChanged();
	if (bGrantDevelopmentItems)
	{
		UE_LOG(LogWItems, Log, TEXT("DEVELOPMENT SAMPLE GRANT Owner=%s Attempt=%s"),
			*OwnerId.ToString(), *AttemptId.ToString());
		for (FName Id : GetDefault<UWItemSettings>()->DevelopmentMissionGrants)
			TryGrantItem(Id);
	}
}

void UWInventoryComponent::EndMission()
{
	if (!ActiveAttempt.IsValid())
		return;
	// 소유자 수명의 장비는 남기고 현재 미션 개체·장착 관계·후속 효과 후보만 제거한다.
	for (const auto& Item : Items)
	{
		if (Item.MissionId.IsValid())
			Equipment.Remove(Item.Id);
	}
	Items.RemoveAll([](const FWOwnedItem& Item) { return Item.MissionId.IsValid(); });
	UE_LOG(LogWItems, Log, TEXT("Mission items cleared Owner=%s Attempt=%s Remaining=%d"),
		*OwnerId.ToString(), *ActiveAttempt.ToString(), Items.Num());
	RecoveredMaterials.Empty();
	RecoveryReceipts.Empty();
	ActiveAttempt.Invalidate();
	bMissionClosed = true;
	NotifyChanged();
}

bool UWInventoryComponent::CanInteract() const
{
	const AActor* Owner = GetOwner();
	const auto* Health = IsValid(Owner) ? Owner->FindComponentByClass<UWHealthComponent>() : nullptr;
	return bReady && !bEnding && !bMissionClosed && HasBegunPlay() && IsRegistered() && IsValid(Owner) &&
		!Owner->IsActorBeingDestroyed() && (!Health || !Health->IsDead());
}

const FWOwnedItem* UWInventoryComponent::FindAt(FName SlotId) const
{
	return Items.FindByPredicate([SlotId](const FWOwnedItem& Item) { return Item.SlotId == SlotId; });
}

bool UWInventoryComponent::IsLocked(FName SlotId) const
{
	const auto* Slot = Slots.Find(SlotId);
	return !Slot || LockedSlots.Contains(SlotId) || (!Slot->CircleId.IsNone() && !UnlockedCircles.Contains(Slot->CircleId));
}

bool UWInventoryComponent::IsCompatible(const FWItemDefinition& Item, const FWItemSlotDefinition& Slot) const
{
	return Slot.bStorage || (Item.CompatibleSlotTypes.HasTagExact(Slot.SlotType) && Item.ItemTags.HasAll(Slot.RequiredItemTags));
}

bool UWInventoryComponent::TryGrantItem(FName DefinitionId)
{
	const auto* Definition = Catalog.Find(DefinitionId);
	if (!CanInteract() || !Definition || Definition->bMaterial || (Progression.IsValid() && Definition->Item.Lifetime == EWItemLifetime::Owner) || (Definition->Item.Lifetime == EWItemLifetime::Mission && !ActiveAttempt.IsValid()))
		return false;
	// 결정적인 보관칸 순서. UI의 배열 인덱스와 실제 위치 ID를 섞지 않는다.
	TArray<FName> Candidates;
	Slots.GetKeys(Candidates);
	Candidates.Sort(FNameLexicalLess());
	for (FName SlotId : Candidates)
	{
		if (Slots[SlotId].bStorage && !IsLocked(SlotId) && !FindAt(SlotId))
		{
			Items.Add({ FGuid::NewGuid(), DefinitionId, SlotId,
				Definition->Item.Lifetime == EWItemLifetime::Mission ? ActiveAttempt : FGuid() });
			UE_LOG(LogWItems, Log, TEXT("Grant Definition=%s Slot=%s Attempt=%s"), *DefinitionId.ToString(), *SlotId.ToString(), *ActiveAttempt.ToString());
			NotifyChanged();
			return true;
		}
	}
	return false;
}

bool UWInventoryComponent::CanMoveItem(const FWItemMoveRequest& Request, FText& OutReason) const
{
	auto Reject = [&OutReason](const TCHAR* Reason) { OutReason = FText::FromString(Reason); return false; };
	// 모든 검증이 끝날 때까지 상태와 리비전을 건드리지 않는다. 취소/잘못된 드롭은 요청 자체가 없다.
	if (!CanInteract() || Request.OwnerId != OwnerId || Request.AttemptId != ActiveAttempt || Request.Revision != Revision)
		return Reject(TEXT("현재 보유 상태가 바뀌었습니다. 다시 드래그하세요."));
	const FWOwnedItem* Item = Items.FindByPredicate([&Request](const FWOwnedItem& Value) { return Value.Id == Request.ItemId; });
	if (!Item || !Request.ItemId.IsValid() || Item->SlotId != Request.SourceSlotId ||
		(Item->MissionId.IsValid() && Item->MissionId != ActiveAttempt))
		return Reject(TEXT("현재 보유 아이템과 출발 위치가 일치하지 않습니다."));
	if (Item->bPermanent && (!Progression.IsValid() || !Progression->CanEditLoadout()))
	{
		OutReason = WRuneCraftingText(TEXT("Permanent.StationOnly"));
		return false;
	}
	const auto* Definition = Catalog.Find(Item->DefinitionId);
	const auto* Target = Slots.Find(Request.TargetSlotId);
	if (!Definition || !Target || Request.SourceSlotId == Request.TargetSlotId || IsLocked(Request.SourceSlotId) || IsLocked(Request.TargetSlotId))
		return Reject(TEXT("잠겼거나 유효하지 않은 슬롯입니다."));
	if (!IsCompatible(Definition->Item, *Target))
		return Reject(TEXT("이 아이템과 호환되지 않는 슬롯입니다."));
	if (FindAt(Request.TargetSlotId))
		return Reject(TEXT("찬 슬롯은 교체하지 않습니다. 먼저 빈 보관칸으로 해제하세요. (임시 규칙)"));

	OutReason = FText::GetEmpty();
	return true;
}

bool UWInventoryComponent::TryMoveItem(const FWItemMoveRequest& Request, FText& OutReason)
{
	if (bMoving || !CanMoveItem(Request, OutReason))
		return false;
	TGuardValue<bool> Guard(bMoving, true);
	auto* Item = Items.FindByPredicate([&Request](const FWOwnedItem& Value) { return Value.Id == Request.ItemId; });
	const auto* Target = Slots.Find(Request.TargetSlotId);

	if (Item->bPermanent)
	{
		// 영구 이동은 진행 거래가 저장하고 알림에서 복원한다. 저장 실패 때 슬롯/효과를 먼저 바꾸지 않는다.
		const auto Result = Progression->TryMovePermanentRune(Progression->GetOwnerId(), Progression->GetRevision(),
			Item->Id, Item->SlotId, Request.TargetSlotId);
		OutReason = Result == EWProgressionResult::Accepted ? FText::GetEmpty() :
			WRuneCraftingText(TEXT("Permanent.SaveFailed"));
		return Result == EWProgressionResult::Accepted;
	}
	UE_LOG(LogWItems, Log, TEXT("Move Owner=%s Item=%s Definition=%s From=%s To=%s Revision=%lld"),
		*OwnerId.ToString(), *Item->Id.ToString(), *Item->DefinitionId.ToString(),
		*Item->SlotId.ToString(), *Request.TargetSlotId.ToString(), Revision);
	Item->SlotId = Request.TargetSlotId;
	// 해제는 장착 개체만 끝낸다. 다른 소켓으로 이동하면 새 장착 ID를 발급한다.
	Equipment.Remove(Item->Id);
	if (!Target->bStorage)
		Equipment.Add(Item->Id, { FGuid::NewGuid(), Item->Id, Item->SlotId });
	OutReason = FText::GetEmpty();
	NotifyChanged();
	return true;
}

FWInventoryView UWInventoryComponent::GetSnapshot() const
{
	FWInventoryView View;
	View.bCanInteract = CanInteract();
	TArray<FName> Ids;
	Slots.GetKeys(Ids);
	Ids.Sort([this](FName A, FName B) { return Slots[A].DisplayOrder == Slots[B].DisplayOrder ? A.LexicalLess(B) : Slots[A].DisplayOrder < Slots[B].DisplayOrder; });
	for (FName Id : Ids)
	{
		const auto& Slot = Slots[Id];
		FWItemSlotView Value;
		Value.SlotId = Id;
		Value.CircleId = Slot.CircleId;
		Value.Label = Slot.DisplayName;
		Value.bStorage = Slot.bStorage;
		Value.bLocked = IsLocked(Id);
		Value.Drag.OwnerId = OwnerId;
		Value.Drag.AttemptId = ActiveAttempt;
		Value.Drag.Revision = Revision;
		Value.Drag.SourceSlotId = Id;
		if (const FWOwnedItem* Item = FindAt(Id))
		{
			if (const auto* Definition = Catalog.Find(Item->DefinitionId))
			{
				Value.DefinitionId = Item->DefinitionId;
				if (const auto* Equipped = Equipment.Find(Item->Id))
					Value.EquipmentId = Equipped->EquipmentId;
				Value.Drag.ItemId = Item->Id;
				Value.ItemName = Definition->Item.DisplayName;
				Value.Description = Definition->Item.Description;
				Value.Color = Definition->Item.Color;
				Value.Icon = Definition->Item.Icon;
				Value.Rarity = Definition->Rarity;
				Value.RarityText = Definition->Rarity == EWRuneRarity::None ? FText::GetEmpty() :
					StaticEnum<EWRuneRarity>()->GetDisplayNameTextByValue(static_cast<int64>(Definition->Rarity));
				Value.TargetQuery = Definition->TargetQuery;
				Value.Modifiers = Definition->Modifiers;
				const auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
				const auto* Ability = Skills ? Skills->FindAbilityInCircle(Slot.CircleId) : nullptr;
				Value.EffectState = GetRuneEffectState(Item->Id, Ability ? Ability->GetAbilityId() : NAME_None);
				if (Value.EffectState == EWRuneEffectState::Active)
					Value.LinkedAbilityId = Ability->GetAbilityId();
			}
		}
		for (FName Target : Ids)
		{
			auto Request = Value.Drag;
			Request.TargetSlotId = Target;
			FText Reason;
			if (CanMoveItem(Request, Reason))
				Value.EligibleTargets.Add(Target);
		}
		View.Slots.Add(Value);
	}
	Circles.GetKeys(Ids);
	Ids.Sort([this](FName A, FName B) { return Circles[A].DisplayOrder == Circles[B].DisplayOrder ? A.LexicalLess(B) : Circles[A].DisplayOrder < Circles[B].DisplayOrder; });
	for (FName Id : Ids)
	{
		FWCircleView Circle;
		Circle.CircleId = Id;
		Circle.Label = Circles[Id].DisplayName;
		Circle.bUnlocked = UnlockedCircles.Contains(Id);
		View.Circles.Add(Circle);
	}
	return View;
}

float UWInventoryComponent::GetSuppressionBonus(FName AbilityId, const FGameplayTagContainer& Tags, const FGameplayTagContainer& Features) const
{
	// 이전 검증 호출의 호환 API다. 실제 실행은 기본값까지 포함한 공용 스탯 계산을 사용한다.
	return WAbilityStats::Resolve(EWAbilityStat::Suppression, 0,
		GetStatModifiers(AbilityId, Tags, { EWAbilityStat::Suppression }, Features));
}

TArray<FWAbilityStatModifier> UWInventoryComponent::GetStatModifiers(FName AbilityId, const FGameplayTagContainer& Tags,
	const TArray<EWAbilityStat>& SupportedStats, const FGameplayTagContainer& Features) const
{
	TArray<FWAbilityStatModifier> Modifiers;
	for (const auto& Item : Items)
	{
		// UI가 선을 켜는 판정과 실제 다음 실행에 복사하는 판정은 같은 함수다.
		if (EvaluateRune(Item, AbilityId, Tags, SupportedStats, Features) == EWRuneEffectState::Active)
			Modifiers.Append(Catalog.Find(Item.DefinitionId)->Modifiers);
	}
	return Modifiers;
}

EWRuneEffectState UWInventoryComponent::GetRuneEffectState(FGuid ItemId, FName AbilityId) const
{
	const auto* Item = Items.FindByPredicate([ItemId](const auto& Value) { return Value.Id == ItemId; });
	if (!Item)
		return EWRuneEffectState::None;
	const auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	const auto* Ability = Skills ? Skills->FindAbility(AbilityId) : nullptr;
	return EvaluateRune(*Item, AbilityId, Ability ? Ability->GetAbilityTags() : FGameplayTagContainer(),
		Ability ? Ability->GetSupportedStats() : TArray<EWAbilityStat>(),
		Ability ? Ability->GetSupportedModifierFeatures() : FGameplayTagContainer());
}

EWRuneEffectState UWInventoryComponent::EvaluateRune(const FWOwnedItem& Item, FName AbilityId, const FGameplayTagContainer& Tags,
	const TArray<EWAbilityStat>& SupportedStats, const FGameplayTagContainer& Features) const
{
	const auto* Definition = Catalog.Find(Item.DefinitionId);
	if (!Definition || Definition->Modifiers.IsEmpty())
		return EWRuneEffectState::None;
	if (!CanInteract() || (!Item.bPermanent && !ActiveAttempt.IsValid()) || (Item.MissionId.IsValid() && Item.MissionId != ActiveAttempt))
		return EWRuneEffectState::Unavailable;
	const auto* Slot = Slots.Find(Item.SlotId);
	if (Slot && Slot->bStorage)
		return EWRuneEffectState::Stored;
	const auto* Equipped = Equipment.Find(Item.Id);
	if (!Slot || !Equipped || Equipped->SlotId != Item.SlotId || IsLocked(Item.SlotId) || !IsCompatible(Definition->Item, *Slot))
		return EWRuneEffectState::Unavailable;
	if (AbilityId.IsNone())
		return EWRuneEffectState::NoAbility;
	const auto* Skills = GetOwner()->FindComponentByClass<UWSkillComponent>();
	const FName AbilityCircle = Skills ? Skills->FindCircleForAbility(AbilityId) : NAME_None;
	if (AbilityCircle.IsNone() || Slot->CircleId.IsNone() || AbilityCircle != Slot->CircleId)
		return EWRuneEffectState::OtherCircle;
	if (Definition->TargetQuery.IsEmpty() || !Definition->TargetQuery.Matches(Tags))
		return EWRuneEffectState::TagMismatch;
	if (!Definition->Supports(SupportedStats, Features))
		return EWRuneEffectState::UnsupportedStat;
	return EWRuneEffectState::Active;
}

void UWInventoryComponent::NotifyChanged()
{
	++Revision;
	OnChanged.Broadcast();
}

void UWInventoryComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	bEnding = true;
	UnbindProgression();
	EndMission();
	Items.Empty();
	Equipment.Empty();
	OnChanged.Clear();
	Super::EndPlay(Reason);
}

void UWInventoryComponent::BindProgression(AController* Controller)
{
	UnbindProgression();
	const auto* PC = Cast<APlayerController>(Controller);
	if (!bReady || !PC || PC->GetPawn() != GetOwner() || !PC->GetLocalPlayer())
		return;
	Progression = PC->GetLocalPlayer()->GetSubsystem<UWPlayerProgression>();
	if (Progression.IsValid())
	{
		Progression->OnChanged.AddUObject(this, &ThisClass::SyncPermanentRunes);
		SyncPermanentRunes();
		// 거점의 첫 Pawn 연결 시에도 재시작 이전의 미정산 성공 영수증을 처리한다.
		if (Progression->CanEditLoadout())
			Progression->TrySettleMaterials();
	}
}

void UWInventoryComponent::UnbindProgression()
{
	if (Progression.IsValid())
		Progression->OnChanged.RemoveAll(this);
	Progression.Reset();
	// 다른 소유자에게 이전 플레이어의 영구 보유/효과가 넘어가지 않게 한다.
	for (const auto& Item : Items)
		if (Item.bPermanent)
			Equipment.Remove(Item.Id);
	Items.RemoveAll([](const auto& Item) { return Item.bPermanent; });
}

void UWInventoryComponent::SyncPermanentRunes()
{
	if (!bReady || !Progression.IsValid() || !Progression->IsReady())
		return;
	TMap<FGuid, FWEquippedItem> Previous = Equipment;
	for (const auto& Item : Items)
		if (Item.bPermanent)
			Equipment.Remove(Item.Id);
	Items.RemoveAll([](const auto& Item) { return Item.bPermanent; });
	for (const auto& Entry : Progression->GetState().PermanentRunes)
	{
		Items.Add({ Entry.Key, Entry.Value.DefinitionId, Entry.Value.SlotId, FGuid(), true });
		if (const auto* Slot = Slots.Find(Entry.Value.SlotId); Slot && !Slot->bStorage)
		{
			const auto* Old = Previous.Find(Entry.Key);
			Equipment.Add(Entry.Key, Old && Old->SlotId == Entry.Value.SlotId ? *Old :
				FWEquippedItem{ FGuid::NewGuid(), Entry.Key, Entry.Value.SlotId });
		}
	}
	NotifyChanged();
}

bool UWInventoryComponent::TryRecoverMaterial(FName DefinitionId, FGuid AttemptId, FGuid RewardId)
{
	const auto* Definition = Catalog.Find(DefinitionId);
	if (!CanInteract() || !Definition || !Definition->bMaterial || !ActiveAttempt.IsValid() ||
		AttemptId != ActiveAttempt || !RewardId.IsValid() || RecoveryReceipts.Contains(RewardId))
		return false;
	auto& Count = RecoveredMaterials.FindOrAdd(DefinitionId);
	if (Count == MAX_int64)
		return false;
	++Count;
	RecoveryReceipts.Add(RewardId);
	UE_LOG(LogWItems, Log, TEXT("Material recovered Definition=%s Attempt=%s Reward=%s Count=%lld"),
		*DefinitionId.ToString(), *AttemptId.ToString(), *RewardId.ToString(), Count);
	NotifyChanged();
	return true;
}
