// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSkillTreeUIBridge.h"
#include "WSkillTreeWidget.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "ProjectW/Systems/Progression/WPlayerProgression.h"

namespace
{
	FText RequestText(EWProgressionResult Result)
	{
		switch (Result)
		{
		case EWProgressionResult::Accepted: return FText::FromString(TEXT("진행을 저장했습니다."));
		case EWProgressionResult::AlreadyLearned: return FText::FromString(TEXT("이미 습득한 노드입니다."));
		case EWProgressionResult::MissingPrerequisite: return FText::FromString(TEXT("선행 노드를 먼저 습득하세요."));
		case EWProgressionResult::InsufficientCurrency: return FText::FromString(TEXT("임무 보상 재화가 부족합니다."));
		case EWProgressionResult::SaveFailed: return FText::FromString(TEXT("저장에 실패했습니다. 진행을 변경하지 않았습니다."));
		default: return FText::FromString(TEXT("현재 요청을 처리할 수 없습니다. 정의와 진행 상태를 확인하세요."));
		}
	}
}

void UWSkillTreeUIBridge::Initialize(APlayerController* Controller, UWSkillTreeWidget* Screen)
{
	Shutdown();
	Widget = Screen;
	ULocalPlayer* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
	Progression = Player ? Player->GetSubsystem<UWPlayerProgression>() : nullptr;
	if (Progression.IsValid())
		ChangeHandle = Progression->OnChanged.AddUObject(this, &ThisClass::Refresh);
	if (Screen)
	{
		Screen->OnPurchaseRequested.AddUObject(this, &ThisClass::Purchase);
		Screen->OnEquipRequested.AddUObject(this, &ThisClass::Equip);
	}
	Refresh();
}

void UWSkillTreeUIBridge::Shutdown()
{
	if (Progression.IsValid())
		Progression->OnChanged.Remove(ChangeHandle);
	if (Widget.IsValid())
	{
		Widget->OnPurchaseRequested.RemoveAll(this);
		Widget->OnEquipRequested.RemoveAll(this);
	}
	ChangeHandle.Reset();
	Progression.Reset();
	Widget.Reset();
	RequestStatus = FText::GetEmpty();
}

void UWSkillTreeUIBridge::Refresh()
{
	if (!Widget.IsValid())
		return;
	FWSkillTreeView View;
	View.bReady = Progression.IsValid() && Progression->IsReady();
	View.Status = RequestStatus.IsEmpty() ? FText::FromString(TEXT("테스트용 임시 UI · 재시작 뒤에도 습득과 잔액을 유지합니다.")) : RequestStatus;
	if (Progression.IsValid())
	{
		View.Currency = Progression->GetState().Currency;
		if (!View.bReady)
			View.Status = FText::FromString(Progression->GetError());
		const auto Benefits = Progression->GetBenefits();
		for (const auto& Entry : Progression->GetRules().GetNodes())
		{
			FWSkillTreeNodeView Node;
			Node.NodeId = Entry.Key;
			Node.Branch = Entry.Value.Branch;
			Node.DisplayName = Entry.Value.DisplayName;
			Node.Description = Entry.Value.Description;
			Node.Cost = Entry.Value.Cost;
			Node.Position = Entry.Value.Position;
			Node.Prerequisites = Entry.Value.Prerequisites;
			Node.bDevelopmentSample = Entry.Value.bDevelopmentSample;
			Node.bActive = Benefits.AbilitiesByNode.Contains(Entry.Key) || Cast<UWLearnAbilityEffect>(Entry.Value.Effect.Get()) != nullptr;
			for (const auto& Equipped : Progression->GetState().EquippedNodes)
				Node.bEquipped |= Equipped.Value == Entry.Key;
			const auto Status = Progression->GetRules().CanPurchase(Progression->GetState(), Entry.Key);
			Node.State = Status == EWProgressionResult::AlreadyLearned ? EWSkillNodeDisplayState::Learned :
				(Status == EWProgressionResult::Accepted ? EWSkillNodeDisplayState::Affordable :
					(Status == EWProgressionResult::InsufficientCurrency ? EWSkillNodeDisplayState::InsufficientCurrency : EWSkillNodeDisplayState::Locked));
			View.Nodes.Add(Node);
		}
		View.Nodes.Sort([](const auto& A, const auto& B) { return A.NodeId.LexicalLess(B.NodeId); });
	}
	Widget->ApplySnapshot(View);
}

void UWSkillTreeUIBridge::Purchase(FName NodeId)
{
	RequestStatus = RequestText(Progression.IsValid() ? Progression->TryPurchase(NodeId) : EWProgressionResult::Unavailable);
	Refresh();
}

void UWSkillTreeUIBridge::Equip(FName NodeId)
{
	RequestStatus = RequestText(Progression.IsValid() ? Progression->TryEquip(NodeId) : EWProgressionResult::Unavailable);
	Refresh();
}
