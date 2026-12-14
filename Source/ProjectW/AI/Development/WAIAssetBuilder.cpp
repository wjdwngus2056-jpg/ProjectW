// Copyright (C) 2026 TeamW. All Rights Reserved.
#include "WAIAssetBuilder.h"
#if WITH_EDITOR
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Decorators/BTDecorator_Blackboard.h"
#include "ProjectW/AI/Services/BTService_WAwareness.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode.h"
#include "BehaviorTreeGraphNode_Decorator.h"
#include "EdGraph/EdGraphSchema.h"
#include "Builders/CubeBuilder.h"
#include "Components/BrushComponent.h"
#include "Model.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#endif

bool UWAIAssetBuilder::BuildAwarenessTree(UBehaviorTree* Tree, UBlackboardData* Board)
{
#if WITH_EDITOR
	if (!Tree || !Board)
		return false;
	Tree->Modify();
	Board->Modify();
	Board->Keys.Empty();
	for (const FName Name : {FName(TEXT("HostileTarget")), FName(TEXT("AlertTarget")), FName(TEXT("FollowLeader"))})
	{
		FBlackboardEntry Entry;
		Entry.EntryName = Name;
		auto* Type = NewObject<UBlackboardKeyType_Object>(Board);
		Type->BaseClass = AActor::StaticClass();
		Entry.KeyType = Type;
		Board->Keys.Add(Entry);
	}
	Tree->BlackboardAsset = Board;
	auto* Root = NewObject<UBTComposite_Selector>(Tree);
	Root->NodeName = TEXT("Combat > Alert > Idle");
	Root->Services.Add(NewObject<UBTService_WAwareness>(Tree));
	Tree->RootNode = Root;
	TArray<TPair<UBTTask_WAction*, UBTDecorator_Blackboard*>> Conditions;
	for (const EWAIAction Action : {EWAIAction::EngageHostile, EWAIAction::WatchHostile, EWAIAction::Idle})
	{
		auto* Task = NewObject<UBTTask_WAction>(Tree);
		Task->Action = Action;
		Task->NodeName = Action == EWAIAction::EngageHostile ? TEXT("Engage confirmed hostile") :
			Action == EWAIAction::WatchHostile ? TEXT("Watch nearby hostile") : TEXT("Idle");
		FBTCompositeChild Child;
		Child.ChildTask = Task;
		if (Action != EWAIAction::Idle)
		{
			auto* Condition = NewObject<UBTDecorator_Blackboard>(Tree);
			// 런타임 분기를 새로 만들지 않고 엔진의 표준 Blackboard 조건을 에디터 속성으로 구성한다.
			auto* KeyProperty = FindFProperty<FStructProperty>(Condition->GetClass(), TEXT("BlackboardKey"));
			auto* Selector = KeyProperty->ContainerPtrToValuePtr<FBlackboardKeySelector>(Condition);
			Selector->SelectedKeyName = Action == EWAIAction::EngageHostile ? TEXT("HostileTarget") : TEXT("AlertTarget");
			Selector->ResolveSelectedKey(*Board);
			FindFProperty<FByteProperty>(Condition->GetClass(), TEXT("FlowAbortMode"))->SetPropertyValue_InContainer(Condition, EBTFlowAbortMode::Both);
			FindFProperty<FByteProperty>(Condition->GetClass(), TEXT("BasicOperation"))->SetPropertyValue_InContainer(Condition, EBasicKeyOperation::Set);
			FindFProperty<FByteProperty>(Condition->GetClass(), TEXT("OperationType"))->SetPropertyValue_InContainer(Condition, EBasicKeyOperation::Set);
			Condition->BuildDescription();
			Conditions.Emplace(Task, Condition);
		}
		Root->Children.Add(Child);
	}
	auto* Graph = NewObject<UBehaviorTreeGraph>(Tree);
	Tree->BTGraph = Graph;
	// 서비스 부착이 중간 UpdateAsset을 호출하면 아직 연결하지 않은 자식이 임시 객체로 제거된다.
	// 전체 그래프가 완성된 뒤 한 번만 컴파일하여 저장 참조를 유지한다.
	Graph->LockUpdates();
	Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
	Graph->OnCreated();
	// 엔진의 누락 Decorator 복원은 인스턴스 지정 전에 오류 검사를 호출한다. 유효한 인스턴스를 먼저 연결한다.
	const auto GraphNodes = Graph->Nodes;
	for (UEdGraphNode* Node : GraphNodes)
	{
		auto* Parent = Cast<UBehaviorTreeGraphNode>(Node);
		if (!Parent)
			continue;
		for (const auto& Condition : Conditions)
		{
			if (Parent->NodeInstance == Condition.Key)
			{
				auto* GraphCondition = NewObject<UBehaviorTreeGraphNode_Decorator>(Graph);
				GraphCondition->NodeInstance = Condition.Value;
				Parent->AddSubNode(GraphCondition, Graph);
			}
		}
	}
	Graph->UnlockUpdates();
	Board->MarkPackageDirty();
	Tree->MarkPackageDirty();
	if (!Tree->RootNode || Tree->RootNode->Children.Num() != 3 || Tree->RootNode->Services.Num() != 1)
		return false;
	for (const FBTCompositeChild& Child : Tree->RootNode->Children)
	{
		if (!IsValid(Child.ChildTask) || Child.ChildTask->HasAnyFlags(RF_Transient))
			return false;
	}
	return Tree->RootNode->Children[0].Decorators.Num() == 1 && Tree->RootNode->Children[1].Decorators.Num() == 1;
#else
	return false;
#endif
}

bool UWAIAssetBuilder::BuildPrototypeTree(UBehaviorTree* Tree, UBlackboardData* Board, const TArray<EWAIAction>& Priorities)
{
#if WITH_EDITOR
	if (!Tree || !Board || Priorities.IsEmpty())
		return false;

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

bool UWAIAssetBuilder::BuildPrototypeNavigation(ANavMeshBoundsVolume* Bounds, FVector FullSize, FVector PathStart, FVector PathEnd, int32 MinimumPathPoints)
{
#if WITH_EDITOR
	if (!Bounds || FullSize.GetMin() <= 0)
		return false;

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

	if (!Builder->Build(World, Bounds))
		return false;

	Bounds->GetBrushComponent()->BuildSimpleBrushCollision();
	Bounds->PostEditChange();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

	if (!Nav)
		return false;

	if (IsRunningCommandlet())
	{
		// 화면 없는 구성은 에디터 프레임이 없으므로 로딩 완료 후 해당 로딩 잠금만 해제한다.
		FlushAsyncLoading();
		Nav->RemoveNavigationBuildLock(ENavigationBuildLock::AsyncLoadLock, UNavigationSystemV1::ELockRemovalRebuildAction::NoRebuild);
	}
	Nav->OnNavigationBoundsUpdated(Bounds);
	// 새 볼륨/기하의 대기 등록을 반영한 뒤 빌드한다. 게임 월드 플레이를 실행하는 호출은 아니다.
	Nav->Tick(0.1f);
	Nav->Build();
	UE_LOG(LogTemp, Log, TEXT("Combat NavMesh bounds=%s data=%d"), *Bounds->GetComponentsBoundingBox().ToString(), Nav->NavDataSet.Num());
	for (ANavigationData* Data : Nav->NavDataSet) if (Data) Data->EnsureBuildCompletion();
	// 자동 플레이 대신 저장할 콘텐츠의 실제 경로 생성만 확인한다.
	UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, PathStart, PathEnd);
	UE_LOG(LogTemp, Log, TEXT("Combat NavMesh path valid=%d partial=%d points=%d length=%.1f"),
		Path && Path->IsValid(), Path && Path->IsPartial(), Path ? Path->PathPoints.Num() : 0, Path ? Path->GetPathLength() : 0);
	// 기존 골목 검사는 우회 꼭짓점 3개를 요구한다. 장애물 없는 보스 검증장은 직선의 양끝 2개면 충분하다.
	return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() >= FMath::Max(2, MinimumPathPoints);
#else
	return false;
#endif
}
