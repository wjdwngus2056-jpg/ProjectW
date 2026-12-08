// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "NativeGameplayTags.h"

/** 스킬의 속성 분류다. 실행 클래스나 입력 슬롯을 선택하는 등록표로 사용하지 않는다. */
namespace WSkillElementTags
{
	PROJECTW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Water);
	PROJECTW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Fire);
}

// 볼트와 빔의 진압 보정을 같은 강화석 기능으로 판정한다.
namespace WSkillFeatureTags
{
	PROJECTW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Suppression);
}
