// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "WAbilityCue.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UAudioComponent;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** 스킬 연출 정의. 같은 행에서 이펙트와 소리를 독립적으로 바꿀 수 있다. */
USTRUCT(BlueprintType)
struct PROJECTW_API FWAbilityCueRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Cue")
	TObjectPtr<UNiagaraSystem> Effect;

	UPROPERTY(EditAnywhere, Category = "Cue", meta = (ClampMin = "0.01"))
	float EffectScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Cue")
	TObjectPtr<USoundBase> Sound;

	/** 지속 빔에 사용할 선택 메시다. 메시의 길이 방향은 로컬 Z축이다. */
	UPROPERTY(EditAnywhere, Category = "Beam")
	TObjectPtr<UStaticMesh> BeamMesh;

	UPROPERTY(EditAnywhere, Category = "Beam")
	TObjectPtr<UMaterialInterface> BeamMaterial;
};

/** 실행 하나에 속한 지속 연출이다. 성공한 충돌 판정의 시작점과 끝점을 그대로 전달받는다. */
struct PROJECTW_API FWAbilityBeamCue
{
	void Start(AActor* Owner, const FDataTableRowHandle& Cue, const FVector& StartPoint, const FVector& EndPoint);
	void Update(const FVector& StartPoint, const FVector& EndPoint);
	void Stop();

private:
	TWeakObjectPtr<UNiagaraComponent> Niagara;
	TWeakObjectPtr<UStaticMeshComponent> Mesh;
	TWeakObjectPtr<UAudioComponent> Audio;
	float Scale = 1.0f;
};

namespace WAbilityCue
{
	/** 확정된 사건의 위치와 회전을 받아 연출만 재생한다. 행을 지정하지 않아도 게임 규칙은 진행된다. */
	void PlayBurst(const UObject* Context, const FDataTableRowHandle& Cue, const FVector& Location, const FRotator& Rotation);
}
