# 공용 AI와 전투 목표

기준: 깨끗한 `develop` / `origin/develop` `7e1e3c1`에서 `feature/CombatObjective` 생성. UE 5.8, 싱글플레이, GAS 미사용.

## 검증 단위

1. 플레이어·AI 공용 체력/피격/최초 사망과 기존 Bolt PointDamage 연결.
2. AIController·시야·NavMesh·Behavior Tree/Blackboard로 근접 적과 테스트 NPC 따라가기, 공통 스킬 요청과 우클릭 작은 범위 공격.
3. 시민 구조 이후 지정 적 전투 개방, 기존 목표 컴포넌트로 사망 1회 보고, 플레이어 사망 실패·소방서 복귀.

체력은 Actor의 `UWHealthComponent`, 관계는 `UWCombatTeamComponent`, 장착/쿨다운/실행은 기존 `UWSkillComponent`와 `UWAbility`가 소유한다. AI는 의도를 요청하며 피해 승인과 미션 진행을 직접 변경하지 않는다. 피아 관계가 명시되지 않은 중립 대상은 피해를 받지 않는다.

## 조사와 선택

- [Gameplay Framework](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-framework-in-unreal-engine): Pawn의 실체와 Controller의 판단을 나눈다.
- [Behavior Tree 개요](https://dev.epicgames.com/documentation/en-us/unreal-engine/behavior-tree-in-unreal-engine---overview): Blackboard의 인지 대상과 재사용 Task로 역할별 행동 우선순위를 구성한다.
- [StateTree 개요](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-state-tree-in-unreal-engine): 상태/전이 중심의 대안이다. 첫 역할별 우선순위·Task 재사용에는 BT를 선택하고 동시에 두 판단 체계를 도입하지 않는다.
- [AI Perception](https://dev.epicgames.com/documentation/en-us/unreal-engine/ai-perception-in-unreal-engine): Sight가 감지 정보를 제공하며 관계/생존/거리 조건은 담당 객체가 재검증한다.
- [Basic Navigation](https://dev.epicgames.com/documentation/en-us/unreal-engine/basic-navigation-in-unreal-engine): NavMeshBoundsVolume과 엔진 경로 추종으로 장애물을 우회한다.

공식 웹 문서 기본 버전은 조사 시 5.9다. 구현 API는 설치된 UE 5.8의 AIModule/NavigationSystem 헤더와 에디터 빌드로 확인한다.

## 검증 정책과 후속 범위

`AI/Data/UWAIAgentProfile`은 관계·시야·속도·트리 정의를 보관한다. `AWAIController`는 현재 시야의 살아 있는 적을 Blackboard에 기록하고 공통 이동/스킬 사용을 요청한다. 역할별 트리의 Selector 우선순위는 몬스터 `EngageHostile → Idle`, 테스트 NPC `FollowLeader → Idle`다. 같은 `UBTTask_WAction`과 Controller를 재사용하며, NPC가 전투도 돕는 후속 구성에서는 동일 EngageHostile Task를 트리에 배치할 수 있다. 현재 테스트 NPC는 따라가기만 실행한다.

근접 공격은 예고 0.8초 뒤 고정 방향 120도·180cm 안의 지정 적을 한 번 검사한다. 우클릭은 캐릭터 높이의 커서 위치에 반경 200cm·최대 거리 850cm·피해 35·쿨다운 3초인 범위 공격이다. Bolt 피해 10, 근접 피해 20과 함께 정식 밸런스가 아닌 검증값이다. 벽 너머 배치/피해와 같은 공격의 대상 중복을 차단한다. 마나·새 자원 규칙은 추가하지 않는다.

`Scripts/ConfigureCombatAI.py`는 일반 `.uasset`인 Blackboard, 역할별 Behavior Tree/프로필, Ability BP, 우클릭 InputAction을 생성한다. 기존 기본공격과 HUD 설정을 보존한다. BT 그래프는 로컬 UE 5.8의 BehaviorTreeEditor API로 저장한다. 화면 없는 commandlet에서는 Slate 위젯이 필요한 `AutoArrange`를 사용하지 않는다. 에디터 의존성은 Editor 빌드에만 추가하며 게임 실행 중 Python을 사용하지 않는다.

`D:/MyProject/ProjectW/AGENTS.md`의 2026-11-25 결정을 따른다. 에디터 빌드·필요한 콘텐츠 구성 확인 후 사용자용 플레이 창 하나를 열고 결과를 기다린다. 새 자동화 묶음·반복 플레이·쿠킹·패키징은 실행하지 않는다. 실제 구조·전투·진압 한 판이 아직 완료되지 않았으므로 조기 패키징 기준을 충족하지 않는다.

박스 몬스터, NPC, 체력·예고·스킬/목표 표시와 기존 결과 확정·즉시 복귀는 **테스트용 임시 표현/UI**다. 정식 모델·애니메이션·상태 피드백·UI로 교체한다. 정식 합류·명령·자율 구조, 몬스터 룬/스캔·보스, 진압·실제 탈출·시퀀스·콘텐츠 밸런스는 후속 범위다.

현재 시민 구조는 플레이어 Pawn만 허용한다. NPC 지원을 추가할 때는 구조 담당 API가 허용된 NPC, 거리, 구조 대상, 현재 시도를 검증해야 한다. AI가 임의로 구조 완료를 집계하거나 기존 구조·미션 검증을 완화하지 않는다.

## 미션 연결과 에셋 교체

- `AWCombatTarget`은 일반 AI 실체에 처치 목표 컴포넌트를 더한 지정 적이다. `RescueCitizen` 선행 조건이 수락된 뒤 전투를 열고, 실제 최초 사망에서만 `TryComplete`를 요청한다. NPC는 목표 컴포넌트를 갖지 않는다.
- 목표 컴포넌트의 `PrerequisiteObjectiveIds`는 기존 현재 시도·컴포넌트 자체 등록·ID·중복 검증에 추가된다. GameMode는 초기화 때 선행 목표 누락·중복·순환까지 거부한다. 구조 조건이나 보고 검증을 완화하지 않는다.
- `AWMissionGameMode`는 현재 플레이어의 사망 알림을 확인해 실패를 한 번 확정한다. 결과 뒤에는 모든 Actor의 스킬·피해 접수, AI 이동/인지, 남은 Bolt를 정리한다. HUD의 복귀 입력은 유지한다.
- 실패 뒤 기존 R 복귀 → 소방서에서 재출동을 사용한다. 새 월드에서 체력·시민·처치·AI·쿨다운·시도 ID를 초기화한다. 같은 맵 즉시 재시작 버튼은 이번 범위가 아니다.
- 지정 적 3체는 체력 60, 플레이어와 테스트 NPC는 100으로 시작한다. NPC도 동일 근접 Ability를 장착하지만 현재 `FollowLeader → Idle` 트리는 전투를 자율 요청하지 않는다. 합류 조건·명령·직접 구조·정식 동료 전투 우선순위는 확정하지 않는다.
- `/Game/AI/Prototype`의 BB/BT/프로필과 `/Game/Actors/AI/Prototype`의 두 BP를 에디터에서 편집할 수 있다. 맵의 `TEST_` 바닥·장애물·NavMeshBounds와 도형은 최소 우회/피아/전투 확인용이다. `Scripts/ConfigureCombatObjective.py`는 이 테스트 콘텐츠를 재구성하므로 수동 편집한 동일 테스트 에셋을 유지할 때 재실행하지 않는다.

## 사용자 직접 확인

1. 한 플레이 창의 소방서에서 패널 선택 → 포탈 출동. 필수 목표 0/4, 체력 100, 시민 SOS, 적 WAIT 상태를 확인한다.
2. 이동하면 `[TEST] FOLLOW` NPC가 따라오는지 확인한다. NPC를 향한 Bolt/범위 공격으로 체력이 줄지 않아야 한다. NPC는 시민을 직접 구조하지 않는다.
3. 시민에게 접근해 화면의 상호작용 키로 구조한다. 1/4 이후 지정 적 3체가 개방되고 시야가 확보되면 추적한다. 장애물 뒤 적은 우회하며, 주황 예고를 보고 이동해 근접 타격을 피할 수 있어야 한다.
4. 좌클릭 Bolt와 우클릭 작은 범위 공격으로 적을 처치한다. 우클릭 쿨다운·거리/벽 거부와 체력/피격/사망 표시를 확인한다. 죽은 적에 다시 공격해도 진행 수량이 늘지 않아야 한다.
5. 4/4 뒤 T는 별도 테스트 결과 확정이다. 실제 탈출이 아니다. R로 소방서에 복귀하고 재출동하면 새 시도·0/4·시민 SOS·적 생존·체력/쿨다운 초기화여야 한다.
6. 같은 창에서 적의 공격을 받아 플레이어가 사망하면 실패 결과가 나오고 AI 공격이 중단되어야 한다. R 복귀 후 새 출동이 가능해야 한다.

2026-11-29 사용자가 직접 플레이 후 의도대로 작동함을 확인했다. 특히 `[TEST] FOLLOW` 팀 AI는 공격 없이 따라가기만 한다고 명시적으로 확인했다. 이는 현재 `FollowLeader → Idle` 트리의 의도다. 같은 공용 AI/스킬 기반을 사용하더라도 이번 테스트 NPC의 트리에는 전투 요청이 없다. 정식 동료 전투·명령·자율 구조 정책은 후속 범위로 유지한다.

## 검증 기록

- 공통 체력 단위: `ProjectWEditor Win64 Development` 빌드 통과. 최종 연결 후 한 창에서 사용자 직접 플레이를 수행했다.
- 공용 AI·근접/범위 스킬: 에디터 빌드 통과. 실제 AI/스킬/우클릭 에셋 구성 commandlet 종료 코드 0, 오류/경고 0. `Saved/Logs/CombatAIConfigure.log`. 초기 구성 중 확인한 화면 의존 자동 정렬과 Python API 차이를 수정했다.
- 최종 미션 연결: 에디터 빌드 통과. `Saved/Logs/CombatObjectiveEditorBuild.log`.
- 맵 구성/저장 및 새 프로세스 읽기 검사 통과. 지정 목표 4개 고유 ID, 구조 선행 조건 3개, AI 4체의 동일 Controller/근접 스킬·서로 다른 트리/관계, 기존 Bolt 장착 보존, 우클릭 매핑 1개를 확인했다. `Saved/CombatObjectiveConfiguredAssets.json`, `Saved/CombatObjectiveReloadAudit.json`.
- 저장한 NavMesh에서 `(1050,0) → (722,247) → (551,228) → (300,0)`의 4점 경로를 확인했다. 맵 로딩의 비동기 잠금은 로딩 완료 후 해제하고 새 볼륨 등록을 반영한 다음 빌드한다. 저장 후 재로딩에서도 부분 경로 없이 유효했다.
- 구성/읽기 commandlet은 종료 코드 0·요약 오류/경고 0이다. 월드 종료 시 `UCrowdManager`가 제거된 RecastNavMesh를 찾는 경고가 1건씩 남는다. 이 프로토타입은 일반 `AAIController` 경로 추종을 사용하며, 저장 후 경로 검사 통과와 별도로 이 종료 경고를 기록한다.
- 기존 왕복 자동화 소스는 구조만으로 결과를 확정하던 전제를 수정하고 추가 적을 공통 Bolt 경로로 처리하도록 갱신했다. 자동화 실행·쿠킹·패키징·추가 플레이는 하지 않았다.
- 사용자 직접 플레이 확인: 2026-11-29 사용자가 “플레이 결과 의도대로 작동하는 것을 확인했어”라고 보고하고, FOLLOW 팀 AI의 따라가기 전용 동작도 확인했다. 에이전트가 추가 플레이 조작이나 창을 실행하지 않았다.
- 해당 사용자 플레이 로그 `Saved/Logs/CombatObjectiveUserPlay.log`에서 서로 다른 시도 3건을 확인했다. 각 시도는 0/4에서 시작하고 구조 수락 뒤 적 3체가 개방됐다. `0A79250B4E0C8B7ABE4CF08D23F4325E`, `5C9B4AC241D83ED63160F4BC3DE85CF9`는 지정 적의 각 사망 보고가 한 번씩 집계되어 4/4 성공 후 복귀했다. `A1D7A9A942EAD5875F68B890F0054459`는 플레이어 체력 0에서 실패를 확정하고 복귀했다. Bolt 10·근접 20·범위 공격 35의 피해 적용도 기록됐다.
- 이번 공용 AI·전투 목표 Goal은 사용자 확인까지 완료했다. 정식 전투 밸런스·동료 자율 전투/구조·진압·실제 탈출·패키징 완료를 의미하지 않는다. PR 병합은 별도 사용자 승인을 기다린다.
