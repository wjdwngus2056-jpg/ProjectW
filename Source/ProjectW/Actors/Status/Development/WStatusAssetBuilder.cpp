// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WStatusAssetBuilder.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

#if WITH_EDITOR
#include "Components/MeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Kismet2/KismetEditorUtilities.h"
#endif

UWStatusPart* UWStatusAssetBuilder::AddPart(UWStatusEffectComponent* Owner, FName Id)
{
	if (!Owner || Id.IsNone())
		return nullptr;
	if (auto* Part = Owner->FindPart(Id))
		return Part;

	// 부위는 컴포넌트 내부에만 소유하며 템플릿 복제/저장에 필요한 공개 archetype 플래그를 부여한다.
	Owner->Modify();
	auto* Part = NewObject<UWStatusPart>(Owner, NAME_None, RF_Transactional | (Owner->IsTemplate() ? RF_ArchetypeObject | RF_Public : RF_NoFlags));
	Part->PartId = Id;
	Owner->Parts.Add(Part);
	return Part;
}

int32 UWStatusAssetBuilder::ConfigureBlueprint(UBlueprint* Blueprint)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf(AActor::StaticClass()) || !Blueprint->SimpleConstructionScript)
		return -1;

	auto* SCS = Blueprint->SimpleConstructionScript.Get();
	auto* CDO = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
	UWStatusEffectComponent* Status = CDO->FindComponentByClass<UWStatusEffectComponent>();
	const TArray<USCS_Node*> Nodes = SCS->GetAllNodes();
	bool bHasMeshes = false;
	for (USCS_Node* Node : Nodes)
	{
		if (auto* Existing = Cast<UWStatusEffectComponent>(Node->ComponentTemplate))
		{
			// 중복 소유자는 임의로 고르거나 합치지 않는다. 작성 오류를 호출자에게 돌려준다.
			if (Status && Status != Existing)
				return -1;
			Status = Existing;
		}
		bHasMeshes |= Node->ComponentTemplate->IsA<UMeshComponent>();
	}
	if (!Status && !bHasMeshes)
		return 0;

	Blueprint->Modify();
	if (!Status)
	{
		auto* Node = SCS->CreateNode(UWStatusEffectComponent::StaticClass(), TEXT("StatusEffects"));
		SCS->AddNode(Node);
		Status = CastChecked<UWStatusEffectComponent>(Node->ComponentTemplate);
		Status->Parts.Empty();
	}
	Status->Modify();
	// 기존 가연성/초기 화재/확산/사용자 테이블을 유지하고 비어 있는 기본 연결만 채운다.
	for (UWStatusPart* Part : Status->Parts)
		if (Part && Status->IsTemplate())
			Part->SetFlags(RF_ArchetypeObject | RF_Public);
	if (!Status->Definitions)
		Status->Definitions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Actors/Status/DT_StatusEffects.DT_StatusEffects"));

	int32 Added = 0;
	if (!Status->ActorTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Character"))))
	{
		for (USCS_Node* Node : Nodes)
		{
			auto* Mesh = Cast<UMeshComponent>(Node->ComponentTemplate);
			if (!Mesh || Mesh->ComponentHasTag(TEXT("Fire.Ignore")))
				continue;
			// 기존 부위의 충돌/표현 연결을 덮어쓰지 않는다. 새 벽/바닥은 물/냉기만 받는다.
			if (Status->FindPart(Node->GetVariableName()))
				continue;
			auto* Part = AddPart(Status, Node->GetVariableName());
			Part->bCombustible = false;
			Part->SurfaceComponent.ComponentProperty = Node->GetVariableName();
			Part->PresentationMeshes = { Part->SurfaceComponent };
			Part->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
			++Added;
		}
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Added;
#else
	return -1;
#endif
}
