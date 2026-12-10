// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAbilityStats.h"

bool FWAbilityStatModifier::IsValid() const
{
	return Stat <= EWAbilityStat::Healing && Operation <= EWStatOperation::Ratio &&
		FMath::IsFinite(Value) && FMath::Abs(Value) <= 1000000;
}

float WAbilityStats::Resolve(EWAbilityStat Stat, float Base, const TArray<FWAbilityStatModifier>& Modifiers)
{
	double Add = 0;
	double Ratio = 0;
	for (const auto& Modifier : Modifiers)
	{
		if (Modifier.Stat != Stat || !Modifier.IsValid())
			continue;
		if (Modifier.Operation == EWStatOperation::Add)
			Add += Modifier.Value;
		else
			Ratio += Modifier.Value;
	}
	// 이전 수압 샘플의 가산 +100 상한을 유지한다. 비율은 가산 이후 한 번 적용한다.
	if (Stat == EWAbilityStat::Suppression)
		Add = FMath::Clamp(Add, -100.0, 100.0);
	const double Final = (static_cast<double>(Base) + Add) * FMath::Max(0.0, 1.0 + Ratio);
	// 음수 회복/쿨다운과 잘못된 콘텐츠의 수치 폭주를 실제 수신점으로 보내지 않는다.
	return FMath::IsFinite(Final) ? static_cast<float>(FMath::Clamp(Final, 0.0, 1000000.0)) : Base;
}
