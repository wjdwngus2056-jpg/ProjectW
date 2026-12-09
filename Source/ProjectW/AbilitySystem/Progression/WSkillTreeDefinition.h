// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "WSkillTreeDefinition.generated.h"

class UWSkillTreeEffect;

UENUM(BlueprintType)
enum class EWSkillTreeBranch : uint8
{
	Firefighting,
	Rescue,
	Melee,
	Strategy
};

/** 행 이름과 NodeId가 같은 안정적인 ID다. 강화 단계도 별도 노드로 표현한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWSkillTreeNode : public FTableRowBase
{
	GENERATED_BODY()

	bool ValidateDefinition(FString& Error) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NodeId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EWSkillTreeBranch Branch = EWSkillTreeBranch::Firefighting;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	/** 모든 선행 노드가 필요하다. 누락·중복·순환은 전체 정의 오류다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> Prerequisites;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0"))
	int64 Cost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UWSkillTreeEffect> Effect;

	/** 화면 배치 값은 판정과 분리하며 선행 연결은 ID로 결정한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector2D Position = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bDevelopmentSample = false;

	/** 기본 제공 스킬도 같은 습득·장착 목록에 포함한다. 무료이며 선행 조건이 없는 노드만 허용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bInitiallyLearned = false;

	/** 의존 시스템이 준비되지 않은 노드도 그래프에 표시하되 거래는 도메인에서 거부한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bImplemented = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(EditCondition="!bImplemented"))
	FText UnavailableReason;
};
