// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WHeartWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

void UWHeartWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	HeartButton->OnHovered.AddUniqueDynamic(this, &ThisClass::Hovered);
	HeartButton->OnUnhovered.AddUniqueDynamic(this, &ThisClass::Unhovered);
	HeartButton->OnClicked.AddUniqueDynamic(this, &ThisClass::Clicked);
}

void UWHeartWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 본체·순환은 머티리얼 Time으로 재생한다. CPU는 짧은 상태 전환 매개변수만 갱신한다.
	HeartMaterial = HeartImage->GetDynamicMaterial();
	if (HeartMaterial)
	{
		HeartMaterial->SetScalarParameterValue(TEXT("MotionStrength"), MotionStrength);
		HeartMaterial->SetScalarParameterValue(TEXT("FlowSpeed"), FlowSpeed);
		HeartMaterial->SetScalarParameterValue(TEXT("HoverBrightness"), HoverBrightness);
		HeartMaterial->SetScalarParameterValue(TEXT("Hover"), 0);
		HeartMaterial->SetScalarParameterValue(TEXT("Upgrade"), -1);
	}
}

void UWHeartWidget::NativeDestruct()
{
	// 화면을 닫은 뒤 다시 만들어도 이전 포인터·일회 연출 상태를 가져가지 않는다.
	bHovered = false;
	HoverAmount = 0;
	UpgradeElapsed = -1;
	HeartMaterial = nullptr;
	Super::NativeDestruct();
}

void UWHeartWidget::Hovered()
{
	bHovered = true;
}

void UWHeartWidget::Unhovered()
{
	bHovered = false;
}

void UWHeartWidget::Clicked()
{
	// 버튼은 입력을 소비하며 같은 클릭을 월드의 공격 요청으로 전달하지 않는다.
	OnClicked.Broadcast();
}

void UWHeartWidget::PlayUpgradeResponse()
{
	UpgradeElapsed = 0;
}

void UWHeartWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (!HeartMaterial)
	{
		return;
	}

	const float Target = bHovered ? 1.0f : 0.0f;
	if (!FMath::IsNearlyEqual(HoverAmount, Target))
	{
		HoverAmount = FMath::FInterpTo(HoverAmount, Target, DeltaSeconds, 12.0f);
		if (FMath::IsNearlyEqual(HoverAmount, Target, 0.002f))
		{
			HoverAmount = Target;
		}
		HeartMaterial->SetScalarParameterValue(TEXT("Hover"), HoverAmount);
	}

	if (UpgradeElapsed >= 0)
	{
		UpgradeElapsed += DeltaSeconds;
		const float Progress = UpgradeElapsed / 1.05f;
		HeartMaterial->SetScalarParameterValue(TEXT("Upgrade"), Progress < 1 ? Progress : -1);
		if (Progress >= 1)
		{
			UpgradeElapsed = -1;
		}
	}
}
