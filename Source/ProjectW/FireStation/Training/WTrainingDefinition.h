// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "WTrainingDefinition.generated.h"

class UStringTable;
class FWSkillTreeRules;
struct FWProgressionState;

/** 행 이름과 NpcId를 일치시킨다. 합류 상태와 월드 Actor는 정의에 보관하지 않는다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWTrainingNpcDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NpcId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> OfferedNodes;
};

/** 화면을 연 NPC 세션과 플레이어 진행도 세대를 함께 전달한다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWTrainingRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FGuid OwnerId;

	UPROPERTY(BlueprintReadOnly)
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly)
	FGuid SessionId;

	UPROPERTY(BlueprintReadOnly)
	FName NpcId;

	UPROPERTY(BlueprintReadOnly)
	FName NodeId;
};

UCLASS(Config=Game, DefaultConfig)
class PROJECTW_API UWTrainingSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="Training")
	TSoftObjectPtr<UDataTable> NpcTable;

	UPROPERTY(Config, EditAnywhere, Category="Training")
	TSoftObjectPtr<UStringTable> TextTable;
};

/** 제공 목록과 패시브 전용 정의·영구 합류를 검증한다. 월드 접근 자격은 NPC와 진행도가 확인한다. */
class PROJECTW_API FWTrainingRules
{
public:
	bool Initialize(const UDataTable* Table, const FWSkillTreeRules& Skills, FString& Error);
	bool ValidateState(const FWProgressionState& State, FString& Error) const;
	bool ValidateNpcIds(const TSet<FName>& Ids) const;
	const FWTrainingNpcDefinition* Find(FName NpcId) const { return Npcs.Find(NpcId); }
	const TMap<FName, FWTrainingNpcDefinition>& GetNpcs() const { return Npcs; }

private:
	TMap<FName, FWTrainingNpcDefinition> Npcs;
};

PROJECTW_API FText WTrainingText(const FString& Key);
