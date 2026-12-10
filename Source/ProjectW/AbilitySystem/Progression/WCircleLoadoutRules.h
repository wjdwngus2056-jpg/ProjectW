// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "InputCoreTypes.h"
#include "WSkillTreeRules.h"
#include "WBasicSkillDefinition.h"
#include "ProjectW/Items/Data/WItemDefinition.h"
#include "WCircleLoadoutRules.generated.h"

/** 입력 자리의 정의다. 서클 수나 단계와 연결하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWHotbarDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FKey DefaultKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DisplayOrder = 0;
};

UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWLoadoutSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> HotbarTable;

	UPROPERTY(Config, EditAnywhere)
	TSoftObjectPtr<UDataTable> BasicSkillTable;
};

/** 저장 후보만 다룬다. 화면 미리보기와 최종 드롭은 동일한 규칙을 사용한다. */
class PROJECTW_API FWCircleLoadoutRules
{
public:
	/** 현재 기본형 장착 경로. 아래 구형 트리 연결 API는 저장/이전 검사 호환용으로만 보존한다. */
	bool InitializeBasics(const UDataTable* CircleTable, const UDataTable* HotbarTable, const UDataTable* BasicTable, FString& Error);
	bool ValidateBasics(const FWProgressionState& State, FString& Error) const;
	bool MigrateBasics(FWProgressionState& State) const;
	EWProgressionResult PlaceBasic(FWProgressionState& Candidate, FName BasicId, FName Target) const;
	const TMap<FName, FWBasicSkillDefinition>& GetBasicSkills() const { return Basics; }
	TArray<FName> OrderedBasics() const;
	bool Initialize(const UDataTable* CircleTable, const UDataTable* HotbarTable,
		const FWSkillTreeRules& Tree, FString& Error);
	bool Validate(const FWProgressionState& State, const FWSkillTreeRules& Tree, FString& Error) const;
	bool Migrate(FWProgressionState& State, const FWSkillTreeRules& Tree, bool bExistingSave = false) const;
	EWProgressionResult Place(FWProgressionState& Candidate, const FWSkillTreeRules& Tree,
		const FWLearnedSkillDrag& Request, const FGuid& Owner, int64 Revision, FName Target, bool bHotbar) const;
	const TMap<FName, FWCircleDefinition>& GetCircles() const { return Circles; }
	const TMap<FName, FWHotbarDefinition>& GetHotbar() const { return Hotbar; }
	TArray<FName> OrderedCircles() const;
	TArray<FName> OrderedHotbar() const;

private:
	TMap<FName, FWBasicSkillDefinition> Basics;
	TMap<FName, FWCircleDefinition> Circles;
	TMap<FName, FWHotbarDefinition> Hotbar;
};
