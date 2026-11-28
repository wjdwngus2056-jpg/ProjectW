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

## 검증 기록

- 공통 체력 단위: `ProjectWEditor Win64 Development` 빌드 통과. 직접 플레이는 최종 연결 후 한 창에서 확인한다.
- 공용 AI·근접/범위 스킬: 에디터 빌드 통과. 실제 AI/스킬/우클릭 에셋 구성 commandlet 종료 코드 0, 오류/경고 0. `Saved/Logs/CombatAIConfigure.log`. 초기 구성 중 확인한 화면 의존 자동 정렬과 Python API 차이를 수정했다.
