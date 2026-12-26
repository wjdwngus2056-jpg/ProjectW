// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WSpellPresentation.h"

#include "ProjectW/AbilitySystem/Base/WAbility.h"
#include "ProjectW/AbilitySystem/Components/WSkillComponent.h"
#include "ProjectW/AbilitySystem/Progression/WBasicSkillDefinition.h"
#include "ProjectW/AbilitySystem/Progression/WCircleLoadoutRules.h"
#include "ProjectW/AbilitySystem/Variants/WSpellVariantDefinition.h"
#include "ProjectW/UI/Theme/WUITheme.h"

namespace
{
	FName ExecutionId(const FWBasicSkillDefinition& Basic)
	{
		// 카탈로그의 행 이름과 실행 AbilityId가 다른 기본형도 같은 경로로 조회한다.
		const UClass* Class = Basic.AbilityClass.LoadSynchronous();
		return Class ? Class->GetDefaultObject<UWAbility>()->GetAbilityId() : NAME_None;
	}
}

uint8 WSpellPresentation::Stage(const FWBasicSkillDefinition& Basic, const UWSkillComponent* Skills)
{
	return Basic.bUsesCircle && Skills ? Skills->GetMissionEnhancementStage(ExecutionId(Basic)) : 0;
}

FText WSpellPresentation::Summary(const FWBasicSkillDefinition& Basic, const UWSkillComponent* Skills)
{
	if (!Basic.bUsesCircle)
		return WUITheme::Text(TEXT("Spell.Summary.Utility"));
	const auto* State = Skills ? Skills->FindMissionSpellState(ExecutionId(Basic)) : nullptr;
	if (!State)
		return WUITheme::Text(TEXT("Spell.Summary.Basic"));

	// 문구는 선택한 정의에서 읽으며 UI가 변주 이름이나 효과를 다시 정의하지 않는다.
	FText First = WUITheme::Text(TEXT("Spell.Summary.Enhanced"));
	const auto* Table = GetDefault<UWSpellVariantSettings>()->DefinitionTable.LoadSynchronous();
	const auto* Variant = Table && Table->GetRowStruct() == FWSpellVariantDefinition::StaticStruct() ?
		Table->FindRow<FWSpellVariantDefinition>(State->VariantId, TEXT("SpellSummary"), false) : nullptr;
	if (Variant)
		First = FText::Format(WUITheme::Text(TEXT("Spell.Summary.First")), Variant->DisplayName,
			Variant->EffectDescription.IsEmpty() ? Variant->Description : Variant->EffectDescription);
	if (State->UpgradeId.IsNone())
		return First;
	const auto& Upgrade = State->Upgrade;
	const FText Second = FText::Format(WUITheme::Text(TEXT("Spell.Summary.Second")), Upgrade.DisplayName,
		Upgrade.EffectDescription.IsEmpty() ? Upgrade.Description : Upgrade.EffectDescription);
	return FText::Format(WUITheme::Text(TEXT("Spell.Summary.Both")), First, Second);
}

TSoftObjectPtr<UTexture2D> WSpellPresentation::IconForAbility(FName AbilityId)
{
	const auto* Table = GetDefault<UWLoadoutSettings>()->BasicSkillTable.LoadSynchronous();
	if (Table && Table->GetRowStruct() == FWBasicSkillDefinition::StaticStruct())
		for (FName Id : Table->GetRowNames())
			if (const auto* Basic = Table->FindRow<FWBasicSkillDefinition>(Id, TEXT("SpellIcon"), false);
				Basic && ExecutionId(*Basic) == AbilityId)
				return Basic->Icon;
	return {};
}
