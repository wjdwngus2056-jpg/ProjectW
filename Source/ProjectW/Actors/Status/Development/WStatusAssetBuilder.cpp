// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WStatusAssetBuilder.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"

#if WITH_EDITOR
#include "Components/MeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WFirePresentationComponent.h"
#include "ProjectW/Actors/Components/WMovementStatusComponent.h"

namespace
{
	void CopyFire(const UWFireStateComponent* Old, UWStatusPart* Part)
	{
		Part->SurfaceComponent = Old->SurfaceComponent;
		Part->ReignitionDelay = Old->ReignitionDelay;
		Part->MaximumIntensity = Old->MaximumIntensity;
		Part->MaximumBurnResistance = Old->MaximumBurnResistance;
		Part->BurnResistanceLossPerSecond = Old->BurnResistanceLossPerSecond;
		Part->bStartsBurning = Old->bStartsBurning;
		Part->RequiredSuppressionTag = Old->RequiredSuppressionTag;
		Part->SpreadSettings = Old->SpreadSettings;
		Part->bCombustible = true;
		Part->bWholeBody = !Old->HasExplicitSurface();
		Part->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
	}

	void BindPresentation(UWFirePresentationComponent* Presentation, const TMap<FName, FName>& Names)
	{
		if (const auto* Id = Names.Find(Presentation->PartId))
			Presentation->PartId = *Id;
		FName OldName = Presentation->StateComponent.ComponentProperty;
		if (OldName.IsNone() && !Presentation->StateComponent.PathToComponent.IsEmpty())
			OldName = FName(*Presentation->StateComponent.PathToComponent);
		if (const auto* Id = Names.Find(OldName))
			Presentation->PartId = *Id;
		Presentation->StateComponent = FComponentReference();
	}
}
#endif

UWStatusPart* UWStatusAssetBuilder::AddPart(UWStatusEffectComponent* Owner, FName Id)
{
	if (!Owner || Id.IsNone())
		return nullptr;
	if (auto* Part = Owner->FindPart(Id))
		return Part;
	auto* Part = NewObject<UWStatusPart>(Owner, NAME_None, RF_Transactional | (Owner->IsTemplate() ? RF_ArchetypeObject | RF_Public : RF_NoFlags));
	Part->PartId = Id;
	Owner->Parts.Add(Part);
	return Part;
}

int32 UWStatusAssetBuilder::MigrateBlueprint(UBlueprint* Blueprint)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf(AActor::StaticClass()) || !Blueprint->SimpleConstructionScript)
		return -1;
	Blueprint->Modify();
	auto* SCS = Blueprint->SimpleConstructionScript.Get();
	auto* CDO = CastChecked<AActor>(Blueprint->GeneratedClass->GetDefaultObject());
	UWStatusEffectComponent* Status = CDO->FindComponentByClass<UWStatusEffectComponent>();
	const TArray<USCS_Node*> Nodes = SCS->GetAllNodes();
	for (USCS_Node* Node : Nodes)
		if (auto* Existing = Cast<UWStatusEffectComponent>(Node->ComponentTemplate))
			Status = Existing;
	bool bNeedsStatus = Status != nullptr;
	for (USCS_Node* Node : Nodes)
		bNeedsStatus |= Node->ComponentTemplate->IsA<UMeshComponent>() || Node->ComponentTemplate->IsA<UWFireStateComponent>();
	if (!bNeedsStatus)
		return 0;
	if (!Status)
	{
		auto* Node = SCS->CreateNode(UWStatusEffectComponent::StaticClass(), TEXT("StatusEffects"));
		SCS->AddNode(Node);
		Status = CastChecked<UWStatusEffectComponent>(Node->ComponentTemplate);
		Status->Parts.Empty();
	}
	Status->Modify();
	// 에디터 템플릿의 내부 부위도 정상적인 공개 archetype으로 저장한다. 인스턴스는 자신의 복제본을 소유한다.
	for (UWStatusPart* Part : Status->Parts)
		if (Part && Status->IsTemplate())
			Part->SetFlags(RF_ArchetypeObject | RF_Public);
	Status->Definitions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Actors/Status/DT_StatusEffects.DT_StatusEffects"));
	TMap<FName, FName> Names;
	int32 Count = 0;
	for (USCS_Node* Node : Nodes)
	{
		if (const auto* Old = Cast<UWFireStateComponent>(Node->ComponentTemplate))
		{
			const FName Id = Old->SurfaceComponent.ComponentProperty.IsNone() ? Node->GetVariableName() : Old->SurfaceComponent.ComponentProperty;
			CopyFire(Old, AddPart(Status, Id));
			Names.Add(Node->GetVariableName(), Id);
			SCS->RemoveNode(Node);
			++Count;
		}
		else if (Node->ComponentTemplate->IsA<UWMovementStatusComponent>())
			SCS->RemoveNode(Node);
	}
	for (USCS_Node* Node : Nodes)
	{
		if (auto* Presentation = Cast<UWFirePresentationComponent>(Node->ComponentTemplate))
			BindPresentation(Presentation, Names);
		if (auto* Mesh = Cast<UMeshComponent>(Node->ComponentTemplate); Mesh && !Mesh->ComponentHasTag(TEXT("Fire.Ignore")))
		{
			// 불연 벽도 물/냉기 표현을 받을 수 있으나 화염 자격은 부여하지 않는다.
			if (!Status->ActorTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Character"))))
			{
				const bool bExisting = Status->FindPart(Node->GetVariableName()) != nullptr;
				auto* Part = AddPart(Status, Node->GetVariableName());
				if (!bExisting)
					Part->bCombustible = false;
				Part->SurfaceComponent.ComponentProperty = Node->GetVariableName();
				Part->PresentationMeshes = { Part->SurfaceComponent };
				Part->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
			}
		}
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Count;
#else
	return -1;
#endif
}

int32 UWStatusAssetBuilder::MigrateActor(AActor* Actor)
{
#if WITH_EDITOR
	if (!Actor)
		return -1;
	TInlineComponentArray<UWFireStateComponent*> OldParts(Actor);
	TInlineComponentArray<UMeshComponent*> Meshes(Actor);
	UWStatusEffectComponent* Status = Actor->FindComponentByClass<UWStatusEffectComponent>();
	if (!Status && OldParts.IsEmpty() && Meshes.IsEmpty())
		return 0;
	Actor->Modify();
	if (!Status)
	{
		Status = NewObject<UWStatusEffectComponent>(Actor, TEXT("StatusEffects"), RF_Transactional);
		Actor->AddInstanceComponent(Status);
		Status->Parts.Empty();
		Status->RegisterComponent();
	}
	Status->Modify();
	Status->Definitions = LoadObject<UDataTable>(nullptr, TEXT("/Game/Actors/Status/DT_StatusEffects.DT_StatusEffects"));
	TMap<FName, FName> Names;
	for (UWFireStateComponent* Old : OldParts)
	{
		const FName Id = Old->SurfaceComponent.ComponentProperty.IsNone() ? Old->GetFName() : Old->SurfaceComponent.ComponentProperty;
		CopyFire(Old, AddPart(Status, Id));
		Names.Add(Old->GetFName(), Id);
		Actor->RemoveInstanceComponent(Old);
		Old->DestroyComponent();
	}
	// 이전 생성 컴포넌트의 클래스명이 부위 ID에 남지 않도록 실제 표면의 안정 로컬 경로로 바꾼다.
	for (UWStatusPart* Part : Status->Parts)
		if (Part && Part->PartId.ToString().StartsWith(TEXT("WFireStateComponent")))
		{
			const FName Previous = Part->PartId;
			Part->PartId = FName(*(TEXT("Surface_") + Part->SurfaceComponent.PathToComponent));
			Names.Add(Previous, Part->PartId);
		}
	for (UWFirePresentationComponent* Presentation : TInlineComponentArray<UWFirePresentationComponent*>(Actor))
		BindPresentation(Presentation, Names);
	if (!Status->ActorTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Character"))))
	{
		for (UMeshComponent* Mesh : Meshes)
		{
			if (Mesh->ComponentHasTag(TEXT("Fire.Ignore")) || Mesh->GetNumMaterials() == 0)
				continue;
			if (Status->Resolve(Mesh))
				continue;
			auto* Part = AddPart(Status, Mesh->GetFName());
			Part->bCombustible = false;
			Part->SurfaceComponent.PathToComponent = Mesh->GetPathName(Actor);
			Part->PresentationMeshes = { Part->SurfaceComponent };
			Part->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
		}
	}
	for (auto* Old : TInlineComponentArray<UWMovementStatusComponent*>(Actor))
	{
		Actor->RemoveInstanceComponent(Old);
		Old->DestroyComponent();
	}
	Actor->MarkPackageDirty();
	return OldParts.Num();
#else
	return -1;
#endif
}
