// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WMissionZoneBuilder.h"

#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Components/SceneComponent.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#endif

UBlueprint* UWMissionZoneBuilder::HarvestZone(const FString& AssetPath, const TArray<AActor*>& Actors)
{
#if WITH_EDITOR
	// 기존 에셋을 덮어쓰지 않는다. 이후 외형 수정은 Blueprint 뷰포트에서 수행한다.
	if (Actors.IsEmpty() || FPackageName::DoesPackageExist(AssetPath))
		return nullptr;
	FKismetEditorUtilities::FHarvestBlueprintFromActorsParams Params;
	Params.bReplaceActors = false;
	Params.bOpenBlueprint = false;
	auto* Blueprint = FKismetEditorUtilities::HarvestBlueprintFromActors(AssetPath, Actors, Params);
	if (!Blueprint || !Blueprint->SimpleConstructionScript)
		return nullptr;

	// 런타임 조합은 메시·충돌을 함께 옮긴다. 자식 컴포넌트까지 이동 가능한 저장 기본값으로 만든다.
	for (USCS_Node* Node : Blueprint->SimpleConstructionScript->GetAllNodes())
	{
		if (auto* Scene = Cast<USceneComponent>(Node->ComponentTemplate))
			Scene->SetMobility(EComponentMobility::Movable);
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Blueprint;
#else
	return nullptr;
#endif
}
