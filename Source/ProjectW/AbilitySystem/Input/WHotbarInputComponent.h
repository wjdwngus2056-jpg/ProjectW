// Copyright (C) 2026 TeamW. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputAction.h"
#include "WHotbarInputComponent.generated.h"

class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
struct FWHotbarDefinition;
struct FWAbilityAim;
DECLARE_MULTICAST_DELEGATE(FWHotbarInputChanged);

/** 엔진의 보호된 매핑 설정을 생성할 때만 채우는 입력 정의다. */
UCLASS()
class PROJECTW_API UWHotbarInputAction : public UInputAction
{
	GENERATED_BODY()

public:
	void Configure(FName Slot, const FText& Label);
};

/** 플레이어 입력 요청자. 단축바 노드를 실제 서클 장착 스킬로 해석하며 판정은 SkillComponent에 맡긴다. */
UCLASS(ClassGroup=(Ability))
class PROJECTW_API UWHotbarInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void BindInput(UEnhancedInputComponent* Input);
	void Shutdown();
	FKey GetKey(FName Slot) const;
	bool TrySetKey(FName Slot, FKey Key, FText& Reason);
	FWHotbarInputChanged OnChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Press(FName Slot);
	void Release(FName Slot);
	// 누를 때와 유지 중 모두 같은 커서 조준 값으로 요청한다.
	bool ReadAim(FWAbilityAim& OutAim) const;
	bool IsReserved(FKey Key) const;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Context;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWHotbarInputAction>> Actions;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> Subsystem;
	TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
	TArray<uint32> BindingHandles;
	// 누른 뒤 재배정되어도 놓기 요청은 최초 실행으로 돌아간다.
	TMap<FName, TPair<FName, uint64>> Executions;
};
