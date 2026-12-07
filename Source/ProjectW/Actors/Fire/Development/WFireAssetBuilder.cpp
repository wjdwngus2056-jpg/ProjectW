// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WFireAssetBuilder.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"

#if WITH_EDITOR
#include "NiagaraComponent.h"
#include "NiagaraEffectType.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraEmitterInstance.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"
#include "NiagaraSystemEmitterState.h"
#include "NiagaraSystemEditorData.h"
#include "Stateless/NiagaraStatelessEmitter.h"
#include "Stateless/NiagaraStatelessEmitterData.h"
#include "Stateless/Modules/NiagaraStatelessModule_AddVelocity.h"
#include "Stateless/Modules/NiagaraStatelessModule_DynamicMaterialParameters.h"
#include "Stateless/Modules/NiagaraStatelessModule_InitializeParticle.h"
#include "Stateless/Modules/NiagaraStatelessModule_ScaleColor.h"
#include "Stateless/Modules/NiagaraStatelessModule_ShapeLocation.h"
#include "Stateless/Modules/NiagaraStatelessModule_SubUVAnimation.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"

namespace
{
	template<typename TDistribution>
	void Bind(TDistribution& Distribution, const FNiagaraTypeDefinition& Type, FName Name)
	{
		Distribution.Mode = ENiagaraDistributionMode::Binding;
		Distribution.ParameterBinding = FNiagaraVariableBase(Type, Name);
	}

	template<typename TValue>
	void AddUserValue(UNiagaraSystem* System, const FNiagaraTypeDefinition& Type, FName Name, const TValue& Value)
	{
		const FNiagaraVariable Variable(Type, Name);
		System->GetExposedParameters().AddParameter(Variable, true);
		const bool bSet = System->GetExposedParameters().SetParameterValue(Value, Variable, false);
		ensureMsgf(bSet, TEXT("Fire user parameter could not be initialized: %s"), *Name.ToString());
	}
}
#endif

bool UWFireAssetBuilder::BuildFireSystem(UNiagaraSystem* System, UMaterialInterface* FlameMaterial,
	UMaterialInterface* SmokeMaterial, UMaterialInterface* EmberMaterial, UNiagaraEffectType* EffectType)
{
#if WITH_EDITOR
	if (!System || !FlameMaterial || !SmokeMaterial || !EmberMaterial || !EffectType ||
		!System->GetPathName().StartsWith(TEXT("/Game/Actors/Fire/")))
	{
		return false;
	}

	UNiagaraSystem* Template = LoadObject<UNiagaraSystem>(nullptr,
		TEXT("/Niagara/DefaultAssets/Templates/Systems/FountainLightweight.FountainLightweight"));
	if (!Template || Template->GetEmitterHandles().IsEmpty())
	{
		return false;
	}
	UNiagaraStatelessEmitter* Source = Template->GetEmitterHandle(0).GetStatelessEmitter();
	if (!Source)
	{
		return false;
	}

	System->Modify();
	// 템플릿의 시스템 스크립트를 유지하고 이미터만 프로젝트 소유 복제본으로 교체한다.
	TSet<FGuid> OldHandles;
	for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		OldHandles.Add(Handle.GetId());
	}
	System->RemoveEmitterHandlesById(OldHandles);
	AddUserValue(System, FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.FireIntensity"), 1.0f);
	AddUserValue(System, FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.FlameSpawnRate"), 12.0f);
	AddUserValue(System, FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.SmokeSpawnRate"), 4.0f);
	AddUserValue(System, FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.EmberSpawnRate"), 3.0f);
	AddUserValue(System, FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.FireExtent"), FVector3f(150, 150, 12));
	AddUserValue(System, FNiagaraTypeDefinition::GetVec2Def(), TEXT("User.FlameSize"), FVector2f(110, 195));
	AddUserValue(System, FNiagaraTypeDefinition::GetVec2Def(), TEXT("User.SmokeSize"), FVector2f(110, 100));
	AddUserValue(System, FNiagaraTypeDefinition::GetColorDef(), TEXT("User.FireColor"), FLinearColor::White);
	AddUserValue(System, FNiagaraTypeDefinition::GetColorDef(), TEXT("User.SmokeColor"), FLinearColor::White);

	const FName Names[] = {TEXT("Flames"), TEXT("Smoke"), TEXT("Embers")};
	const FName RateNames[] = {TEXT("User.FlameSpawnRate"), TEXT("User.SmokeSpawnRate"), TEXT("User.EmberSpawnRate")};
	UMaterialInterface* Materials[] = {FlameMaterial, SmokeMaterial, EmberMaterial};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UNiagaraStatelessEmitter* Emitter = DuplicateObject<UNiagaraStatelessEmitter>(Source, System,
			MakeUniqueObjectName(System, UNiagaraStatelessEmitter::StaticClass(), Names[Index]));
		auto* Initialize = Cast<UNiagaraStatelessModule_InitializeParticle>(Emitter->GetModule(UNiagaraStatelessModule_InitializeParticle::StaticClass()));
		auto* Shape = Cast<UNiagaraStatelessModule_ShapeLocation>(Emitter->GetModule(UNiagaraStatelessModule_ShapeLocation::StaticClass()));
		auto* Velocity = Cast<UNiagaraStatelessModule_AddVelocity>(Emitter->GetModule(UNiagaraStatelessModule_AddVelocity::StaticClass()));
		auto* Color = Cast<UNiagaraStatelessModule_ScaleColor>(Emitter->GetModule(UNiagaraStatelessModule_ScaleColor::StaticClass()));
		if (!Initialize || !Shape || !Velocity || !Color)
		{
			UE_LOG(LogWFire, Error, TEXT("Fire builder: engine lightweight template is missing required modules"));
			return false;
		}
		for (const TObjectPtr<UNiagaraStatelessModule>& Module : Emitter->GetModules())
		{
			Module->SetIsModuleEnabled(!Module->CanDisableModule());
		}
		Shape->SetIsModuleEnabled(true);
		Velocity->SetIsModuleEnabled(true);
		Color->SetIsModuleEnabled(true);
		// 경량 이미터는 NormalizedAge를 머티리얼의 ParticleRelativeTime으로 출력하지 않는다.
		// 내부 나이를 DynamicMaterialParameter.X로 명시해서 투명도가 항상 0이 되지 않게 한다.
		auto* MaterialParameters = Cast<UNiagaraStatelessModule_DynamicMaterialParameters>(
			Emitter->GetModule(UNiagaraStatelessModule_DynamicMaterialParameters::StaticClass()));
		if (!MaterialParameters)
		{
			return false;
		}
		MaterialParameters->SetIsModuleEnabled(true);
		MaterialParameters->bParameter0Enabled = true;
		MaterialParameters->bParameter1Enabled = false;
		MaterialParameters->bParameter2Enabled = false;
		MaterialParameters->bParameter3Enabled = false;
		MaterialParameters->Parameter0.bXChannelEnabled = true;
		MaterialParameters->Parameter0.bYChannelEnabled = false;
		MaterialParameters->Parameter0.bZChannelEnabled = false;
		MaterialParameters->Parameter0.bWChannelEnabled = false;
		MaterialParameters->Parameter0.XChannelDistribution.InitCurve({0.0f, 1.0f});
		Initialize->LifetimeDistribution.InitRange(Index == 0 ? 1.45f : Index == 1 ? 1.1f : 0.55f,
			Index == 0 ? 1.9f : Index == 1 ? 1.65f : 0.9f);
		Initialize->SpriteRotationDistribution.InitRange(Index == 1 ? -30.0f : -10.0f, Index == 1 ? 30.0f : 10.0f);
		if (Index < 2)
		{
			// 템플릿의 6cm 입자 대신 편집 중에도 불꽃의 실제 초기 크기를 남긴다.
			Initialize->SpriteSizeDistribution.InitConstant(Index == 0 ? FVector2f(110, 195) : FVector2f(110, 100));
			Bind(Initialize->SpriteSizeDistribution, FNiagaraTypeDefinition::GetVec2Def(),
				Index == 0 ? TEXT("User.FlameSize") : TEXT("User.SmokeSize"));
		}
		else
		{
			Initialize->SpriteSizeDistribution.InitConstant(FVector2f(3, 9));
		}
		Initialize->ColorDistribution = FNiagaraDistributionColor(FLinearColor::White);
		Shape->ShapePrimitive = ENSM_ShapePrimitive::Box;
		Shape->CoordinateSpace = ENiagaraCoordinateSpace::Simulation;
		Shape->BoxSize.InitConstant(FVector3f(150, 150, 12));
		Bind(Shape->BoxSize, FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.FireExtent"));
		Velocity->VelocityType = ENSM_VelocityType::Linear;
		Velocity->CoordinateSpace = ENiagaraCoordinateSpace::World;
		Velocity->LinearVelocityDistribution.Mode = ENiagaraDistributionMode::NonUniformRange;
		Velocity->LinearVelocityDistribution.Min = Index == 0 ? FVector3f(-8, -8, 12) : Index == 1 ? FVector3f(-10, -10, 55) : FVector3f(-18, -18, 90);
		Velocity->LinearVelocityDistribution.Max = Index == 0 ? FVector3f(8, 8, 30) : Index == 1 ? FVector3f(20, 20, 95) : FVector3f(18, 18, 240);
		// 편집 UI가 Min/Max를 복원할 때도 같은 범위를 쓰도록 원본 채널값을 함께 저장한다.
		const FVector3f MinVelocity = Velocity->LinearVelocityDistribution.Min;
		const FVector3f MaxVelocity = Velocity->LinearVelocityDistribution.Max;
		Velocity->LinearVelocityDistribution.ChannelConstantsAndRanges =
			{MinVelocity.X, MinVelocity.Y, MinVelocity.Z, MaxVelocity.X, MaxVelocity.Y, MaxVelocity.Z};
		Bind(Color->ScaleDistribution, FNiagaraTypeDefinition::GetColorDef(), Index == 1 ? TEXT("User.SmokeColor") : TEXT("User.FireColor"));

		// 짧은 루프를 사용하여 강도에 따른 발생량 변경을 최대 0.25초 안에 반영한다.
		FStructProperty* StateProperty = FindFProperty<FStructProperty>(Emitter->GetClass(), TEXT("EmitterState"));
		if (!StateProperty)
		{
			return false;
		}
		auto* State = StateProperty->ContainerPtrToValuePtr<FNiagaraEmitterStateData>(Emitter);
		*State = FNiagaraEmitterStateData();
		State->LoopBehavior = ENiagaraLoopBehavior::Infinite;
		State->LoopDuration.InitConstant(0.25f);
		State->InactiveResponse = ENiagaraEmitterInactiveResponse::Complete;
		while (Emitter->GetNumSpawnInfos() > 0)
		{
			FGuid Id = Emitter->GetSpawnInfoByIndex(0)->SourceId;
			Emitter->RemoveSpawnInfoBySourceId(Id);
		}
		FNiagaraStatelessSpawnInfo& Spawn = Emitter->AddSpawnInfo();
		Spawn.SourceId = FGuid::NewGuid();
		Spawn.Type = ENiagaraStatelessSpawnInfoType::Rate;
		Spawn.Rate.InitConstant(Index == 0 ? 12 : Index == 1 ? 4 : 3);
		Bind(Spawn.Rate, FNiagaraTypeDefinition::GetFloatDef(), RateNames[Index]);
		TArray<UNiagaraRendererProperties*> OldRenderers = Emitter->GetRenderers();
		for (UNiagaraRendererProperties* Renderer : OldRenderers)
		{
			Emitter->RemoveRenderer(Renderer, FGuid());
		}
		auto* Renderer = NewObject<UNiagaraSpriteRendererProperties>(Emitter);
		Renderer->Material = Materials[Index];
		Renderer->FacingMode = ENiagaraSpriteFacingMode::FaceCamera;
		Renderer->Alignment = ENiagaraSpriteAlignment::Unaligned;
		Renderer->SortMode = ENiagaraSortMode::None;
		if (Index == 0)
		{
			// 원본 Flame02는 16x4, 64프레임이다. 하단 피벗으로 불꽃의 뿌리가 표면에 붙는다.
			auto* SubUV = Cast<UNiagaraStatelessModule_SubUVAnimation>(Emitter->GetModule(UNiagaraStatelessModule_SubUVAnimation::StaticClass()));
			if (!SubUV)
			{
				return false;
			}
			SubUV->SetIsModuleEnabled(true);
			SubUV->NumFrames = 64;
			SubUV->AnimationMode = ENSMSubUVAnimation_Mode::Linear;
			Renderer->SubImageSize = FVector2D(16, 4);
			Renderer->PivotInUVSpace = FVector2D(0.5, 1);
		}
		Emitter->AddRenderer(Renderer, FGuid());
		Emitter->MarkPackageDirty();
		FNiagaraEmitterHandle Handle(*Emitter);
		Handle.SetName(Names[Index], *System);
		System->AddEmitterHandleDirect(Handle);
	}

	EffectType->Modify();
	EffectType->UpdateFrequency = ENiagaraScalabilityUpdateFrequency::Medium;
	EffectType->CullReaction = ENiagaraCullReaction::DeactivateImmediateResume;
	EffectType->SignificanceHandler = NewObject<UNiagaraSignificanceHandlerDistance>(EffectType);
	FNiagaraSystemScalabilitySettings Settings;
	Settings.bCullByDistance = true;
	Settings.MaxDistance = 5000;
	Settings.bCullMaxInstanceCount = true;
	Settings.MaxInstances = 64;
	EffectType->SystemScalabilitySettings.Settings = {Settings};
	EffectType->PostEditChange();
	EffectType->MarkPackageDirty();
	System->SetEffectType(EffectType);
	System->bFixedBounds = true;
	System->SetFixedBounds(FBox(FVector(-600, -600, -100), FVector(600, 600, 650)));
	// 핸들을 직접 추가했으므로 템플릿의 이전 노드를 지우고 새 편집 그래프를 동기화한다.
	if (auto* EditorData = Cast<UNiagaraSystemEditorData>(System->GetEditorData()))
	{
		EditorData->SynchronizeOverviewGraphWithSystem(*System);
		EditorData->SyncUserScriptVariables(System);
	}
	System->PostEditChange();
	System->RequestCompile(true);
	System->WaitForCompilationComplete(true, false);
	System->MarkPackageDirty();
	UE_LOG(LogWFire, Log, TEXT("Fire presentation built System=%s Emitters=%d Ready=%d"),
		*System->GetPathName(), System->GetNumEmitters(), System->IsReadyToRun());
	return System->IsReadyToRun();
#else
	return false;
#endif
}

FString UWFireAssetBuilder::DescribeFireSystem(UNiagaraSystem* System)
{
#if WITH_EDITOR
	if (System)
	{
		System->WaitForCompilationComplete(true, false);
		FString Result = FString::Printf(TEXT("Ready=%d Emitters=%d"), System->IsReadyToRun(), System->GetNumEmitters());
		Result += FString::Printf(TEXT(" FlameRate=%.1f SmokeRate=%.1f"),
			System->GetExposedParameters().GetParameterValue<float>(FNiagaraVariableBase(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.FlameSpawnRate"))),
			System->GetExposedParameters().GetParameterValue<float>(FNiagaraVariableBase(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.SmokeSpawnRate"))));
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			const UNiagaraStatelessEmitter* Emitter = Handle.GetStatelessEmitter();
			Result += FString::Printf(TEXT(" %s:Lightweight=%d"), *Handle.GetName().ToString(), Emitter != nullptr);
			if (Emitter && Emitter->GetEmitterData())
			{
				const auto Data = Emitter->GetEmitterData();
				Result += FString::Printf(TEXT("(Executable=%d,Spawns=%d,Lifetime=%.2f,SpawnScale=%.2f,Renderers=%d,Attributes=%d)"),
					Data->bCanEverExecute, Data->SpawnInfos.Num(), Data->LifetimeRange.Min, Data->SpawnCountScale,
					Data->RendererProperties.Num(), Data->ParticleDataSetCompiledData->Variables.Num());
				if (const auto* Initialize = Emitter->GetModule<UNiagaraStatelessModule_InitializeParticle>())
				{
					Result += FString::Printf(TEXT(" SizeBinding=%s SizeMode=%d SizeFallback=%s Color=%s"),
						*Initialize->SpriteSizeDistribution.ParameterBinding.GetName().ToString(),
						int32(Initialize->SpriteSizeDistribution.Mode),
						*Initialize->SpriteSizeDistribution.Min.ToString(),
						Initialize->ColorDistribution.Values.IsEmpty() ? TEXT("Empty") : *Initialize->ColorDistribution.Values[0].ToString());
				}
				for (const UNiagaraRendererProperties* Properties : Data->RendererProperties)
				{
					if (const auto* Sprite = Cast<UNiagaraSpriteRendererProperties>(Properties))
					{
						Result += FString::Printf(TEXT(" Material=%s SizeAttribute=%s SubUV=%s AgeAttribute=%s"),
							*GetPathNameSafe(Sprite->Material), *Sprite->SpriteSizeBinding.GetDataSetBindableVariable().GetName().ToString(),
							*Sprite->SubImageSize.ToString(), *Sprite->NormalizedAgeBinding.GetDataSetBindableVariable().GetName().ToString());
					}
				}
			}
		}
		return Result;
	}
#endif
	return TEXT("Unavailable");
}

FString UWFireAssetBuilder::DescribeFireInstances(UNiagaraSystem* System)
{
#if WITH_EDITOR
	if (System)
	{
		FString Result;
		// 경량 이미터는 엔진 기본 DumpComponents의 입자 수 출력 대상에서 제외되어 별도로 읽는다.
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			UNiagaraComponent* Component = *It;
			if (!IsValid(Component) || Component->IsTemplate() || Component->GetAsset() != System)
			{
				continue;
			}
			Result += FString::Printf(TEXT("\n%s Active=%d Visible=%d Paused=%d"),
				*Component->GetPathName(), Component->IsActive(), Component->IsVisible(), Component->IsPaused());
			if (const auto Controller = Component->GetSystemInstanceController())
			{
				Controller->WaitForConcurrentTickAndFinalize();
				Result += FString::Printf(TEXT(" Age=%.3f State=%d"), Controller->GetAge(), int32(Controller->GetActualExecutionState()));
				if (const FNiagaraSystemInstance* Instance = Controller->GetSystemInstance_Unsafe())
				{
					for (const FNiagaraEmitterInstanceRef& Emitter : Instance->GetEmitters())
					{
						Result += FString::Printf(TEXT(" %s:Particles=%d,State=%d"),
							*Emitter->GetEmitterHandle().GetName().ToString(), Emitter->GetNumParticles(), int32(Emitter->GetExecutionState()));
					}
				}
			}
		}
		return Result;
	}
#endif
	return TEXT("Unavailable");
}
