// Copyright (C) 2026 TeamW. All Rights Reserved.

#include "WFireSurfaceBuilder.h"

#if WITH_EDITOR
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "ProjectW/Actors/Collision/WCollisionChannels.h"
#include "ProjectW/Actors/Components/WFireStateComponent.h"
#include "ProjectW/Actors/Components/WStatusEffectComponent.h"
#include "ProjectW/Actors/Status/Development/WStatusAssetBuilder.h"
#include "ProjectW/Actors/Components/WFirePresentationComponent.h"
#endif

int32 UWFireSurfaceBuilder::ClearSurfaceBindings(UBlueprint* Blueprint)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->SimpleConstructionScript)
		return 0;
	Blueprint->Modify();
	auto* SCS = Blueprint->SimpleConstructionScript.Get();
	const TArray<USCS_Node*> Nodes = SCS->GetAllNodes();
	int32 Removed = 0;
	for (USCS_Node* Node : Nodes)
	{
		if (Node->ComponentTemplate->IsA<UWStatusEffectComponent>() || Node->ComponentTemplate->IsA<UWFireStateComponent>() || Node->ComponentTemplate->IsA<UWFirePresentationComponent>())
		{
			// ActorComponent에는 공간상의 부모가 없다. RemoveNodeAndPromoteChildren의 부모 검사 대상이 아니다.
			SCS->RemoveNode(Node);
			++Removed;
		}
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Removed;
#else
	return 0;
#endif
}

int32 UWFireSurfaceBuilder::ConfigureBuilding(UBlueprint* Blueprint, UMaterialInterface* Timber, UMaterialInterface* Roof, UNiagaraSystem* Flames,
	bool bIgniteFirstPost)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->SimpleConstructionScript || !Timber || !Roof || !Flames)
		return 0;
	Blueprint->Modify();
	auto* SCS = Blueprint->SimpleConstructionScript.Get();
	const TArray<USCS_Node*> OriginalNodes = SCS->GetAllNodes();
	for (USCS_Node* Node : OriginalNodes)
	{
		auto* Mesh = Cast<UStaticMeshComponent>(Node->ComponentTemplate);
		const FString Name = Node->GetVariableName().ToString();
		if (!Mesh || !Mesh->GetStaticMesh())
			continue;
		// 임시 벽 덩어리에 파묻힌 기둥을 노출해 실제 보이는 목재 표면을 맞힐 수 있게 한다.
		if (Name.Contains(TEXT("_Mass")) && !Mesh->ComponentHasTag(TEXT("Fire.WallInset")))
		{
			FVector Scale = Mesh->GetRelativeScale3D();
			Scale.X = FMath::Max(0.1, Scale.X - 0.48);
			Scale.Y = FMath::Max(0.1, Scale.Y - 0.48);
			Mesh->SetRelativeScale3D(Scale);
			Mesh->ComponentTags.Add(TEXT("Fire.WallInset"));
		}
		if ((!Name.Contains(TEXT("_Roof_")) && !Name.Contains(TEXT("_Ridge"))) || Name.Contains(TEXT("_Section")))
			continue;

		// 기존 길이·방향·외형을 보존하고 로컬 Y 방향으로 세 구간을 만든다. 새 파손/물리 에셋은 없다.
		const FVector OriginalScale = Mesh->GetRelativeScale3D();
		const double SegmentLength = Mesh->GetStaticMesh()->GetBoundingBox().GetSize().Y * OriginalScale.Y / 3.0;
		USCS_Node* Parent = SCS->FindParentNode(Node);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			auto* Part = SCS->CreateNode(UStaticMeshComponent::StaticClass(), FName(Name + FString::Printf(TEXT("_Section%d"), Index)));
			auto* Template = CastChecked<UStaticMeshComponent>(Part->ComponentTemplate);
			UEngine::CopyPropertiesForUnrelatedObjects(Mesh, Template);
			Template->SetRelativeScale3D(FVector(OriginalScale.X, OriginalScale.Y / 3.0, OriginalScale.Z));
			Template->SetRelativeLocation(Mesh->GetRelativeLocation() + Mesh->GetRelativeRotation().RotateVector(FVector(0, (Index - 1) * SegmentLength, 0)));
			if (Parent)
				Parent->AddChildNode(Part);
			else
				SCS->AddNode(Part);
		}
		SCS->RemoveNode(Node);
	}

	USCS_Node* StatusNode = SCS->FindSCSNode(TEXT("StatusEffects"));
	if (!StatusNode)
	{
		StatusNode = SCS->CreateNode(UWStatusEffectComponent::StaticClass(), TEXT("StatusEffects"));
		SCS->AddNode(StatusNode);
	}
	auto* Status = CastChecked<UWStatusEffectComponent>(StatusNode->ComponentTemplate);
	Status->Parts.Empty();
	int32 Count = 0;
	bool bInitialPostAssigned = false;
	const TArray<USCS_Node*> SurfaceNodes = SCS->GetAllNodes();
	for (USCS_Node* Node : SurfaceNodes)
	{
		auto* Mesh = Cast<UStaticMeshComponent>(Node->ComponentTemplate);
		const FString Name = Node->GetVariableName().ToString();
		const bool bPost = Name.Contains(TEXT("_Post_"));
		const bool bRoof = Name.Contains(TEXT("_Roof_")) || Name.Contains(TEXT("_Ridge"));
		if (!Mesh || (!bPost && !bRoof))
			continue;
		Mesh->SetMaterial(0, bPost ? Timber : Roof);
		Mesh->ComponentTags.AddUnique(UWFirePresentationComponent::SurfaceMeshTag);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Mesh->SetCollisionResponseToChannel(WCollisionChannels::SkillProjectile, ECR_Block);
		if (bRoof)
		{
			// 지붕의 실제 표면은 물/화염 스킬을 받되 기존 비보행/카메라 통과 정책을 유지한다.
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Mesh->SetCollisionResponseToChannel(WCollisionChannels::PlayerCharacter, ECR_Ignore);
			Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			Mesh->SetCanEverAffectNavigation(false);
		}
		const FName StateName(TEXT("FireState_") + Name);
		const FName PresentationName(TEXT("FirePresentation_") + Name);
		auto* State = UWStatusAssetBuilder::AddPart(Status, Node->GetVariableName());
		State->TargetTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Status.Target.Surface")));
		State->SurfaceComponent.ComponentProperty = Node->GetVariableName();
		State->MaximumBurnResistance = 180;
		State->bStartsBurning = bIgniteFirstPost && bPost && !bInitialPostAssigned;
		bInitialPostAssigned |= State->bStartsBurning;
		State->SpreadSettings.Radius = 160;
		State->SpreadSettings.IgnitionProbability = 0.15f;
		State->SpreadSettings.Interval = 2;
		USCS_Node* PresentationNode = SCS->FindSCSNode(PresentationName);
		if (!PresentationNode)
		{
			PresentationNode = SCS->CreateNode(UWFirePresentationComponent::StaticClass(), PresentationName);
			SCS->AddNode(PresentationNode);
		}
		auto* Presentation = CastChecked<UWFirePresentationComponent>(PresentationNode->ComponentTemplate);
		Presentation->PartId = State->PartId;
		Presentation->StateComponent = FComponentReference();
		Presentation->FlameSystem = Flames;
		Presentation->FlameSizeMultiplier = 0.65f;
		++Count;
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	Blueprint->MarkPackageDirty();
	return Count;
#else
	return 0;
#endif
}
