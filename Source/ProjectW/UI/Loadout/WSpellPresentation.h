// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"

class UWSkillComponent;
class UTexture2D;
struct FWBasicSkillDefinition;

/** HUD와 술법 창이 같은 실행 ID·확정 상태를 읽는 표시 변환이다. 장착이나 강화 판정은 하지 않는다. */
namespace WSpellPresentation
{
	PROJECTW_API uint8 Stage(const FWBasicSkillDefinition& Basic, const UWSkillComponent* Skills);
	PROJECTW_API FText Summary(const FWBasicSkillDefinition& Basic, const UWSkillComponent* Skills);
	/** 변주 후보도 실행 ID에 대응하는 같은 기본형 아이콘을 사용한다. */
	PROJECTW_API TSoftObjectPtr<UTexture2D> IconForAbility(FName AbilityId);
}
