// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "WMovementStatusComponent.generated.h"

/** 플레이어/AI의 현재 이동 보정 위에 상태 배율만 합성한다. */
UCLASS()
class PROJECTW_API UWStatusCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual float GetMaxSpeed() const override;

	/** 스킬의 준비·이동·회복 동안 경로 추종과 이동 입력을 잠근다. 소유 객체/실행 ID가 모두 맞아야 해제한다. */
	bool BeginActionMovement(UObject* Source, uint64 ExecutionId);
	bool OwnsActionMovement(const UObject* Source, uint64 ExecutionId) const;
	bool HasActionMovement() const { return ActionSource.IsValid(); }
	bool MoveAction(const UObject* Source, uint64 ExecutionId, const FVector& Delta, FHitResult& Hit);
	void EndActionMovement(const UObject* Source, uint64 ExecutionId);

	/** 흡인 등 외부 변위. 바닥·현재 행동 소유권·캡슐 차단을 지키며 이동 모드/속도를 변경하지 않는다. */
	bool MoveExternal(const FVector& Delta, FHitResult& Hit);

protected:
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void PhysicsRotation(float DeltaTime) override;

private:
	// 강한 순환 참조 없이 실행 주체의 수명만 확인한다. 다른 이동 모드 변경은 복원으로 덮어쓰지 않는다.
	TWeakObjectPtr<UObject> ActionSource;
	uint64 ActionExecutionId = 0;
	EMovementMode PreviousActionMode = MOVE_Walking;
	static constexpr uint8 ActionCustomMode = 1;
};
