// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ProjectW : ModuleRules
{
	public ProjectW(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PrivateDependencyModuleNames.AddRange(new string[] { "AnimGraphRuntime", "Niagara" });
		// 필수 동선은 미션 계획기가 소유하고 PCG는 안전한 장식 점만 인스턴싱한다.
		PrivateDependencyModuleNames.Add("PCG");
		// 미션 진입·귀환의 선택 LevelSequence 재생만 담당한다.
		PrivateDependencyModuleNames.AddRange(new string[] { "LevelSequence", "MovieScene" });
		// 공용 AI의 인지·행동 트리와 엔진 NavMesh 경로 추종을 사용한다.
		PublicDependencyModuleNames.AddRange(new string[] { "AIModule", "NavigationSystem", "GameplayTasks" });
		if (Target.bBuildEditor)
		{
			// AnimBP·Blend Space와 UMG Designer 최초 구성은 에디터 보조 도구에만 의존한다.
			PrivateDependencyModuleNames.AddRange(new string[] { "AnimGraph", "BlueprintGraph", "KismetCompiler", "UMGEditor" });
			PrivateDependencyModuleNames.AddRange(new string[] { "BehaviorTreeEditor", "AIGraph", "UnrealEd" });
			// 경량 Niagara 에셋 구성 도구에서만 엔진의 Stateless 편집 API를 사용한다.
			PrivateIncludePaths.Add(System.IO.Path.Combine(GetModuleDirectory("Niagara"), "Internal"));
			PrivateDependencyModuleNames.AddRange(new string[] { "NiagaraEditor", "NiagaraShader", "RenderCore", "RHI" });
			PrivateIncludePaths.Add(System.IO.Path.Combine(GetModuleDirectory("NiagaraShader"), "Internal"));
		}
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags" });
		// 화면은 UMG로 작성하고 Slate는 네이티브 위젯 배치에만 사용한다.
		PublicDependencyModuleNames.Add("UMG");
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
