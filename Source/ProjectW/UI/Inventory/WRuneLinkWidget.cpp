// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WRuneLinkWidget.h"

void UWRuneLinkWidget::ApplyState(bool bActive)
{
	bConnected = bActive;
	if (ActiveGlow)
		ActiveGlow->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (InactiveLine)
		InactiveLine->SetVisibility(bActive ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	// 선은 표시 전용이며 아래 슬롯으로 전달되는 드래그 입력을 가로막지 않는다.
	SetVisibility(ESlateVisibility::HitTestInvisible);
}
