// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WCharacterAnimationAssetBuilder.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Curves/CurveFloat.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "ProjectW/Actors/Player/Animation/WPlayerAnimInstance.h"
#include "ReferenceSkeleton.h"
#endif

bool UWCharacterAnimationAssetBuilder::BakeInPlace(UAnimSequence* Target, UAnimSequence* Source)
{
#if WITH_EDITOR
	if (!Target || !Source || !Target->GetPathName().StartsWith(TEXT("/Game/Assets/GameAnimationSample/Sobanggun/Locomotion/")) ||
		!Target->GetDataModel() || !Source->GetDataModel())
	{
		return false;
	}
	if (!Target->bEnableRootMotion && Target->HasCurveData(TEXT("TurnYaw"), true))
	{
		return true;
	}

	TArray<FTransform> Hips;
	TArray<FTransform> SourceRoots;
	Target->GetDataModel()->GetBoneTrackTransforms(TEXT("Hips"), Hips);
	Source->GetDataModel()->GetBoneTrackTransforms(TEXT("root"), SourceRoots);
	if (Hips.Num() < 2 || SourceRoots.IsEmpty())
	{
		return false;
	}

	Target->Modify();
	const FVector RefHips = Target->GetSkeleton()->GetReferenceSkeleton().GetRefBonePose()[0].GetTranslation();
	const double StartYaw = SourceRoots[0].Rotator().Yaw;
	const double FrameRate = Target->GetDataModel()->GetFrameRate().AsDecimal();
	TArray<FVector> Positions;
	TArray<FQuat> Rotations;
	TArray<FVector> Scales;
	TArray<FRichCurveKey> TurnKeys;
	double UnwrappedYaw = 0.0;
	double LastYaw = StartYaw;
	for (int32 Index = 0; Index < Hips.Num(); ++Index)
	{
		const int32 SourceIndex = FMath::Min(Index, SourceRoots.Num() - 1);
		const double Yaw = SourceRoots[SourceIndex].Rotator().Yaw;
		UnwrappedYaw += FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
		LastYaw = Yaw;
		const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(UnwrappedYaw));
		Positions.Add(FVector(RefHips.X, RefHips.Y, Hips[Index].GetTranslation().Z));
		Rotations.Add((Turn.Inverse() * Hips[Index].GetRotation()).GetNormalized());
		Scales.Add(Hips[Index].GetScale3D());
		TurnKeys.Emplace(static_cast<float>(Index / FrameRate), static_cast<float>(UnwrappedYaw));
	}

	// Hips는 별도 지면 루트가 아니므로 ForceRootLock을 끄고 골반의 상하 키를 그대로 재생한다.
	IAnimationDataController& Controller = Target->GetController();
	Controller.OpenBracket(NSLOCTEXT("CharacterAnimation", "BakeInPlace", "소방군 제자리 이동 구성"), false);
	const bool bKeysSet = Controller.SetBoneTrackKeys(TEXT("Hips"), Positions, Rotations, Scales, false);
	const FAnimationCurveIdentifier Curve(TEXT("TurnYaw"), ERawCurveTrackTypes::RCT_Float);
	if (!Target->HasCurveData(TEXT("TurnYaw"), true))
	{
		Controller.AddCurve(Curve, AACF_DefaultCurve, false);
	}
	Controller.SetCurveKeys(Curve, TurnKeys, false);
	Controller.CloseBracket(false);
	Target->bEnableRootMotion = false;
	Target->bForceRootLock = false;

	// 공통 접지 이름으로 루프의 발 주기를 맞춘다. Idle·회전에는 마커를 강제로 추가하지 않는다.
	if (!Target->GetName().Contains(TEXT("Turn")) && !Target->GetName().Contains(TEXT("Idle")))
	{
		Target->AuthoredSyncMarkers.Reset();
		for (const auto& Foot : {TPair<FName, FName>(TEXT("contact_l"), TEXT("LeftPlant")),
			TPair<FName, FName>(TEXT("contact_r"), TEXT("RightPlant"))})
		{
			float Previous = Source->EvaluateCurveData(Foot.Key, 0.0f, true);
			for (int32 Index = 1; Index < Hips.Num() - 1; ++Index)
			{
				const float Time = Index / FrameRate;
				const float Value = Source->EvaluateCurveData(Foot.Key, Time, true);
				if (Previous < 0.5f && Value >= 0.5f)
				{
					FAnimSyncMarker Marker;
					Marker.MarkerName = Foot.Value;
					Marker.Time = Time;
					Marker.TrackIndex = 0;
					Target->AuthoredSyncMarkers.Add(Marker);
				}
				Previous = Value;
			}
		}
	}
	Target->RefreshCacheData();
	Target->PostEditChange();
	Target->MarkPackageDirty();
	return bKeysSet;
#else
	return false;
#endif
}

bool UWCharacterAnimationAssetBuilder::ConfigureLocomotion(UAnimBlueprint* Blueprint, UBlendSpace* BlendSpace,
	UAnimSequence* Idle, const TArray<UAnimSequence*>& Walk, const TArray<UAnimSequence*>& Run,
	const TArray<float>& WalkRates, const TArray<float>& RunRates, float WalkSpeed, float RunSpeed)
{
#if WITH_EDITOR
	if (!Blueprint || !BlendSpace || !Idle || Walk.Num() != 8 || Run.Num() != 8 ||
		WalkRates.Num() != 8 || RunRates.Num() != 8 || WalkSpeed <= 0.0f || RunSpeed <= WalkSpeed ||
		!Blueprint->GetPathName().StartsWith(TEXT("/Game/Actors/Character/Animation/")))
	{
		return false;
	}
	for (UAnimSequence* Sequence : Walk)
	{
		if (!Sequence || Sequence->GetSkeleton() != Idle->GetSkeleton())
		{
			return false;
		}
	}
	for (UAnimSequence* Sequence : Run)
	{
		if (!Sequence || Sequence->GetSkeleton() != Idle->GetSkeleton())
		{
			return false;
		}
	}

	BlendSpace->Modify();
	while (BlendSpace->GetNumberOfBlendSamples() > 0)
	{
		BlendSpace->DeleteSample(BlendSpace->GetNumberOfBlendSamples() - 1);
	}
	FBlendParameter& Direction = const_cast<FBlendParameter&>(BlendSpace->GetBlendParameter(0));
	Direction.DisplayName = TEXT("Direction");
	Direction.Min = -180.0f;
	Direction.Max = 180.0f;
	Direction.GridNum = 8;
	Direction.bWrapInput = true;
	FBlendParameter& Speed = const_cast<FBlendParameter&>(BlendSpace->GetBlendParameter(1));
	Speed.DisplayName = TEXT("Speed");
	Speed.Min = 0.0f;
	Speed.Max = RunSpeed;
	Speed.GridNum = 6;
	BlendSpace->TargetWeightInterpolationSpeedPerSec = 8.0f;
	BlendSpace->InterpolationParam[0].InterpolationTime = 0.0f;
	BlendSpace->InterpolationParam[1].InterpolationTime = 0.0f;
	const float Angles[] = {0.0f, -45.0f, -90.0f, -135.0f, 180.0f, 135.0f, 90.0f, 45.0f};
	// 속도를 억지로 같게 만들지 않고, 각 방향의 실제 보폭을 이동 속도 곡선과 BS에 함께 기록한다.
	auto MakeSpeedCurve = [](const TCHAR* Name)
	{
		const FString PackageName = FString(TEXT("/Game/Assets/GameAnimationSample/Sobanggun/Locomotion/")) + Name;
		const FString ObjectPath = PackageName + TEXT(".") + Name;
		UCurveFloat* Curve = FindObject<UCurveFloat>(nullptr, *ObjectPath);
		if (!Curve && FPackageName::DoesPackageExist(PackageName))
		{
			Curve = LoadObject<UCurveFloat>(nullptr, *ObjectPath);
		}
		if (!Curve)
		{
			Curve = NewObject<UCurveFloat>(CreatePackage(*PackageName), Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Curve);
		}
		Curve->Modify();
		Curve->FloatCurve.Reset();
		return Curve;
	};
	UCurveFloat* WalkCurve = MakeSpeedCurve(TEXT("Curve_WalkDirectionSpeed"));
	UCurveFloat* RunCurve = MakeSpeedCurve(TEXT("Curve_RunDirectionSpeed"));
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float WalkSampleSpeed = WalkSpeed / WalkRates[Index];
		const float RunSampleSpeed = RunSpeed / RunRates[Index];
		const FKeyHandle WalkKey = WalkCurve->FloatCurve.AddKey(Angles[Index], WalkSampleSpeed);
		const FKeyHandle RunKey = RunCurve->FloatCurve.AddKey(Angles[Index], RunSampleSpeed);
		WalkCurve->FloatCurve.SetKeyInterpMode(WalkKey, RCIM_Linear);
		RunCurve->FloatCurve.SetKeyInterpMode(RunKey, RCIM_Linear);
		BlendSpace->AddSample(Idle, FVector(Angles[Index], 0.0f, 0.0f));
		const int32 WalkIndex = BlendSpace->AddSample(Walk[Index], FVector(Angles[Index], WalkSampleSpeed, 0.0f));
		const int32 RunIndex = BlendSpace->AddSample(Run[Index], FVector(Angles[Index], RunSampleSpeed, 0.0f));
		if (WalkIndex == INDEX_NONE || RunIndex == INDEX_NONE)
		{
			return false;
		}
		const_cast<FBlendSample&>(BlendSpace->GetBlendSamples()[WalkIndex]).RateScale = 1.0f;
		const_cast<FBlendSample&>(BlendSpace->GetBlendSamples()[RunIndex]).RateScale = 1.0f;
	}
	// 후진의 양 끝에 같은 클립·속도를 배치해 -180/180 경계를 닫는다.
	BlendSpace->AddSample(Idle, FVector(-180.0f, 0.0f, 0.0f));
	BlendSpace->AddSample(Walk[4], FVector(-180.0f, WalkSpeed / WalkRates[4], 0.0f));
	BlendSpace->AddSample(Run[4], FVector(-180.0f, RunSpeed / RunRates[4], 0.0f));
	WalkCurve->FloatCurve.AddKey(-180.0f, WalkSpeed / WalkRates[4]);
	RunCurve->FloatCurve.AddKey(-180.0f, RunSpeed / RunRates[4]);
	WalkCurve->MarkPackageDirty();
	RunCurve->MarkPackageDirty();
	BlendSpace->ValidateSampleData();
	BlendSpace->ResampleData();
	BlendSpace->PostEditChange();
	BlendSpace->MarkPackageDirty();

	// 기존 변수 바인딩과 Blend Space 플레이어는 유지하고 정지 회전용 슬롯만 결과 앞에 넣는다.
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	bool bConnected = false;
	for (UEdGraph* Graph : Graphs)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (Cast<UAnimGraphNode_Slot>(Node))
			{
				bConnected = true;
			}
		}
		if (bConnected)
		{
			break;
		}
		UAnimGraphNode_Root* Root = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (auto* Found = Cast<UAnimGraphNode_Root>(Node))
			{
				Root = Found;
			}
		}
		if (!Root)
		{
			continue;
		}
		UEdGraphPin* Result = Root->FindPin(TEXT("Result"));
		if (!Result || Result->LinkedTo.Num() != 1)
		{
			return false;
		}
		UEdGraphPin* OriginalPose = Result->LinkedTo[0];
		FGraphNodeCreator<UAnimGraphNode_Slot> Creator(*Graph);
		UAnimGraphNode_Slot* Slot = Creator.CreateNode();
		Slot->Node.SlotName = TEXT("DefaultSlot");
		Slot->Node.bAlwaysUpdateSourcePose = true;
		Slot->NodePosX = Root->NodePosX - 180;
		Slot->NodePosY = Root->NodePosY;
		Creator.Finalize();
		UEdGraphPin* SlotOutput = nullptr;
		for (UEdGraphPin* Pin : Slot->Pins)
		{
			if (Pin->Direction == EGPD_Output)
			{
				SlotOutput = Pin;
			}
		}
		UEdGraphPin* SourcePin = Slot->FindPin(TEXT("Source"));
		if (!SlotOutput || !SourcePin)
		{
			return false;
		}
		Result->BreakAllPinLinks();
		SourcePin->MakeLinkTo(OriginalPose);
		SlotOutput->MakeLinkTo(Result);
		bConnected = true;
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return bConnected && Blueprint->Status != BS_Error;
#else
	return false;
#endif
}

bool UWCharacterAnimationAssetBuilder::ConfigureStandingAim(UAnimBlueprint* Blueprint, FName SpineBone)
{
#if WITH_EDITOR
	if (!Blueprint || !Blueprint->ParentClass || !Blueprint->ParentClass->IsChildOf(UWPlayerAnimInstance::StaticClass()) ||
		!Blueprint->TargetSkeleton || Blueprint->TargetSkeleton->GetReferenceSkeleton().FindBoneIndex(SpineBone) == INDEX_NONE)
	{
		return false;
	}

	const FName RotationVariable = GET_MEMBER_NAME_CHECKED(UWPlayerAnimInstance, StandingAimRotation);
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		if (Graph->GetFName() != TEXT("AnimGraph"))
		{
			continue;
		}

		UEdGraphPin* Result = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (const auto* Variable = Cast<UK2Node_VariableGet>(Node); Variable && Variable->GetVarName() == RotationVariable)
			{
				return Blueprint->Status != BS_Error;
			}
			if (Cast<UAnimGraphNode_Root>(Node))
			{
				Result = Node->FindPin(TEXT("Result"));
			}
		}
		if (!Result || Result->LinkedTo.Num() != 1)
		{
			return false;
		}

		Blueprint->Modify();
		Graph->Modify();
		UEdGraphNode* Output = Result->GetOwningNode();
		UEdGraphPin* OriginalPose = Result->LinkedTo[0];
		FGraphNodeCreator<UAnimGraphNode_ModifyBone> AimCreator(*Graph);
		auto* AimNode = AimCreator.CreateNode();
		AimNode->Node.BoneToModify.BoneName = SpineBone;
		AimNode->Node.RotationMode = BMM_Additive;
		AimNode->Node.RotationSpace = BCS_ComponentSpace;
		AimNode->NodePosX = OriginalPose->GetOwningNode()->NodePosX + 420;
		AimNode->NodePosY = Output->NodePosY;
		AimCreator.Finalize();

		FGraphNodeCreator<UK2Node_VariableGet> ValueCreator(*Graph);
		auto* ValueNode = ValueCreator.CreateNode();
		ValueNode->VariableReference.SetSelfMember(RotationVariable);
		ValueNode->NodePosX = AimNode->NodePosX - 270;
		ValueNode->NodePosY = AimNode->NodePosY + 210;
		ValueCreator.Finalize();

		UEdGraphPin* Rotation = AimNode->FindPin(TEXT("Rotation"), EGPD_Input);
		UEdGraphPin* AimInput = AimNode->FindPin(TEXT("ComponentPose"), EGPD_Input);
		UEdGraphPin* AimOutput = AimNode->FindPin(TEXT("Pose"), EGPD_Output);
		UEdGraphPin* Value = ValueNode->GetValuePin();
		if (!Rotation || !AimInput || !AimOutput || !Value)
		{
			return false;
		}

		// 에디터 스키마가 로컬 포즈와 컴포넌트 포즈 사이의 변환 노드를 연결한다.
		Output->NodePosX = AimNode->NodePosX + 420;
		Result->BreakAllPinLinks();
		const UEdGraphSchema* Schema = Graph->GetSchema();
		if (!Schema->TryCreateConnection(Value, Rotation) || !Schema->TryCreateConnection(OriginalPose, AimInput) ||
			!Schema->TryCreateConnection(AimOutput, Result))
		{
			return false;
		}

		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		return Blueprint->Status != BS_Error;
	}
#endif
	return false;
}
