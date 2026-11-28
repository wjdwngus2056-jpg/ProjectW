// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAIAssetBuilder.h"
#if WITH_EDITOR
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTreeGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Builders/CubeBuilder.h"
#include "Components/BrushComponent.h"
#include "Model.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#endif

bool UWAIAssetBuilder::BuildPrototypeTree(UBehaviorTree* Tree, UBlackboardData* Board, const TArray<EWAIAction>& Priorities)
{
#if WITH_EDITOR
	if (!Tree || !Board || Priorities.IsEmpty()) return false;
	// 명시적으로 호출한 테스트 에셋에만 정의를 작성한다. 인스턴스 동작은 기존 엔진이 실행한다.
	Tree->Modify();
	Board->Modify();
	Board->Keys.Empty();
	for (const FName Name : { FName(TEXT("HostileTarget")), FName(TEXT("FollowLeader")) })
	{
		FBlackboardEntry Entry;
		Entry.EntryName = Name;
		auto* Key = NewObject<UBlackboardKeyType_Object>(Board);
		Key->BaseClass = AActor::StaticClass();
		Entry.KeyType = Key;
		Board->Keys.Add(Entry);
	}
	Tree->BlackboardAsset = Board;
	auto* Root = NewObject<UBTComposite_Selector>(Tree);
	Tree->RootNode = Root;
	for (EWAIAction Action : Priorities)
	{
		auto* Task = NewObject<UBTTask_WAction>(Tree);
		Task->Action = Action;
		Task->NodeName = Action == EWAIAction::EngageHostile ? TEXT("Engage visible hostile") : Action == EWAIAction::FollowLeader ? TEXT("Follow assigned ally") : TEXT("Idle");
		FBTCompositeChild Child;
		Child.ChildTask = Task;
		Root->Children.Add(Child);
	}
	// 런타임 노드뿐 아니라 편집 가능한 실제 BT 그래프도 함께 저장한다.
	auto* Graph = NewObject<UBehaviorTreeGraph>(Tree);
	Tree->BTGraph = Graph;
	Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
	Graph->OnCreated();
	Graph->UpdateAsset();
	// AutoArrange는 Slate 위젯을 요구하므로 화면 없는 commandlet에서는 호출하지 않는다.
	Board->MarkPackageDirty();
	Tree->MarkPackageDirty();
	return Tree->RootNode && Tree->RootNode->Children.Num() == Priorities.Num();
#else
	return false;
#endif
}

bool UWAIAssetBuilder::BuildPrototypeNavigation(ANavMeshBoundsVolume* Bounds, FVector FullSize, FVector PathStart, FVector PathEnd)
{
#if WITH_EDITOR
	if (!Bounds || FullSize.GetMin() <= 0) return false;
	UWorld* World = Bounds->GetWorld();
	Bounds->Modify();
	if (!Bounds->Brush)
	{
		Bounds->Brush = NewObject<UModel>(Bounds, NAME_None, RF_Transactional);
		Bounds->Brush->Initialize(nullptr, true);
	}
	auto* Builder = NewObject<UCubeBuilder>(Bounds);
	Builder->X = FullSize.X;
	Builder->Y = FullSize.Y;
	Builder->Z = FullSize.Z;
	Bounds->BrushBuilder = Builder;
	if (!Builder->Build(World, Bounds)) return false;
	Bounds->GetBrushComponent()->BuildSimpleBrushCollision();
	Bounds->PostEditChange();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Nav) return false;
	Nav->OnNavigationBoundsUpdated(Bounds);
	Nav->Build();
	for (ANavigationData* Data : Nav->NavDataSet) if (Data) Data->EnsureBuildCompletion();
	// 자동 플레이 대신 저장할 콘텐츠의 실제 경로 생성만 확인한다.
	UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, PathStart, PathEnd);
	return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= 2;
#else
	return false;
#endif
}
