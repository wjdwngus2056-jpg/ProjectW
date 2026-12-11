#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "WMissionDefinition.generated.h"

class ULevelSequence;

USTRUCT(BlueprintType)
struct PROJECTW_API FWMissionDefinition : public FTableRowBase
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName DisplayName = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TSoftObjectPtr<UWorld> MissionLevel;

	/** 이 ID의 배치 액터를 맵에서 찾는다. 비워 두면 에디터에 놓인 위치로 시작한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Placement")
	FName SeedLayoutId = NAME_None;

	/** 각 ID에 해당하는 월드 대상이 정확히 하나 필요하다. 실행 중 완료 상태와 분리한 정의다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Objectives")
	TArray<FName> RequiredObjectiveIds = { TEXT("RescueCitizen") };

	/** 지정 필수 구조 목표만 영구 NPC와 연결한다. 일반 시민 임무는 빈 목록을 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission|Recruitment")
	TMap<FName, FName> RescueNpcByObjective;

	/** 첫 검증 스토리를 실제 게시판에서 항상 수주할 수 있게 한다. 재수락도 중복 합류하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission|Recruitment")
	bool bAlwaysOffer = false;

	/** 이 ID의 탈출 지점이 월드에 정확히 하나 있어야 한다. 목표 완료와 성공 수락을 분리한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Extraction")
	FName ExtractionPointId = TEXT("StationExit");

	/** 미지정·재생 불가일 때도 정상 진행한다. 실제 연출 에셋은 후속 콘텐츠다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Sequence")
	TSoftObjectPtr<ULevelSequence> EntrySequence;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Sequence")
	TSoftObjectPtr<ULevelSequence> ReturnSequence;

	/** 성공 탈출의 영구 재화 기본량. 0은 미설정이며 개발 샘플과 최종 밸런스를 구분한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission|Reward", meta=(ClampMin="0"))
	int64 SuccessCurrencyReward = 0;

	/** 이전 써클 검증 미션만 샘플을 유지한다. 실제 선택 보상 검증 미션에서는 끈다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mission|Prototype")
	bool bGrantDevelopmentItems = true;
};
