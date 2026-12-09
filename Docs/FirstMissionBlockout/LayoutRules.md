# 첫 미션 규칙 배치

기준: `develop 4668e06`, `feature/first-mission-layout-rules`, UE 5.8.3 (CL 58210709). 건물과 마당의 자리 → 출입구 연결·높이 → 관문·담장 → 장식 순서다. 한 구역에서 기존 툇마루 가옥·점포·창고를 재사용한다. 동료 NPC·식생·새 외부 모델·패키징은 이번 범위에 포함하지 않는다.

## 구현 전 조사와 선택

- [Epic PCG 노드 레퍼런스](https://dev.epicgames.com/documentation/unreal-engine/procedural-content-generation-framework-node-reference-in-unreal-engine): 공간 데이터의 필터·Difference·Self Pruning·Static Mesh Spawner는 장식 분포에 적합하다. 관문 폭·담장 연결·건물 출입은 필수 연결 제약이므로 C++ 계획에서 먼저 확정한다. 첫 버전은 계획기가 건물·출입구·이동/교전 통로·목표 주변을 제외한 점만 만들고, PCG의 Create Points → Static Mesh Spawner가 기존 석재를 배치한다. 식생은 같은 제외 규칙에 추후 연결할 수 있다. 장식도 완료된 뒤 NavMesh를 빌드한다.
- [Epic NavMesh 갱신 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine): 충돌 기하가 바뀌므로 Dynamic을 유지한다. 기존 GameMode의 준비 상태·시작 빌드·경로 검증·목표 등록 순서를 재사용한다. Dynamic Modifiers Only로 새 기하의 보행면을 대신하지 않는다.
- 웹 문서의 현재 표시는 5.9다. 실제 API는 설치된 5.8.3의 `PCGGraph.h`(AddNodeOfType/AddEdge), `PCGCreatePoints.h`(PointsToCreate), `PCGStaticMeshSpawner.h`, `PCGComponent.h`(GenerateLocal/bGenerated/IsGenerating), `NavigationSystem.h` 및 기존 `WMissionSeedLayout`/`WMissionGameMode`와 대조했다. PCG 플러그인만 사용하고 새 Runtime 모듈·최상위 소스 도메인은 추가하지 않는다.
- 에디터 commandlet의 실제 경계·충돌 조사: [LayoutModuleSurvey.json](./LayoutModuleSurvey.json). 직선벽은 `(0,0)`→`(300,0)`, 코너벽은 `(150,0)`↔`(0,-150)`이며 높이는 208.6cm다. 300cm 보, 반경 25cm의 기존 기둥, 폭 300cm의 GT 지붕을 조립하면 기둥 사이 보행 폭은 250cm다. 문루 전체와 423cm 상승/138.5cm 폭의 문루 계단 대신 작은 평지 관문을 사용한다. 기존 건물의 자체 계단·기단 높이와 부위별 화재는 유지한다.

## 규칙과 편집 책임

`WFirstMissionLayoutPlan`은 월드를 변경하지 않는 공간 계획이다. 주동·점포·창고 각각의 위치와 0/90/180/270도 방향을 시드로 먼저 탐색한다. 후보는 실제 외곽·보행 폭·출입 여유·관문 앞 공간을 만족할 때만 채택한다. 완성된 배치나 정해진 북쪽/동쪽 건물 자리를 고르는 목록은 사용하지 않는다. 동일 설정/시드는 후보 탐색 순서까지 재현한다.

주동 출입구의 전면 여유에서 안마당과 내부 담장·중문을 도출한다. 각 건물의 대지, 연결 마당과 목표 주변을 3m 셀로 합친 뒤 그 결과의 꺾인 외곽을 추적한다. 외곽을 사각형으로 먼저 정하지 않는다. 외곽의 오목한 모서리와 내부 모서리는 실제 코너 연결점을 회전해 맞춘다. 끝에 코너가 하나인 벽은 `150 + 300*n` 길이이며 부재를 늘리거나 반쪽 임시 메시를 만들지 않는다.

관문 개구는 화재 상태와 무관하게 열린다. 2026-12-09 사용자 피드백에 따라 중문의 진압 전용 적재물 Actor와 숨은 보행 충돌·NavArea 차단을 제거했다. 발화/진압/재점화가 메시의 위치·크기나 통행 여부를 바꾸지 않는다. 내부 담장 측면의 골목은 별도 접근 경로로 유지하며, 별도의 평행 담장/H자 검증 구간은 만들지 않는다. 관문 기둥·보·지붕의 부위별 화재는 그대로 사용한다.

`FM_LayoutRules`의 Details에서 `BuildingPlacementBounds`, 보행 폭·교전 여유·관문 앞 깊이, `MainCourtDepth`·`SideWallLength`, 벽 연결점과 관문 부재 연결 높이를 조정한다. `Buildings`의 Footprint/Doors는 각 건물 Actor 로컬 좌표다. `UseFixedPlacement`를 켜면 제작자가 먼저 정한 위치·회전으로 해당 건물을 고정하고 나머지를 생성한다. 이 첫 버전의 모듈 연결 격자는 3m이며 건물은 네 직각 방향을 지원한다.

`PreviewSeed` → **Rebuild Preview**는 구조물 재조립과 PCG 장식을 요청한다. **Show Connections**는 보행 폭·출입점·관문 앞 회전 공간을 30초간 표시한다. `Perimeter`, `GateCenter`, `OuterGateCenter`, 경로와 장식 점은 읽기 전용 결과다. 큰 바닥/내비게이션 볼륨은 이 구역의 지지·검증 범위이며 새 박스 건축 외형을 추가하지 않는다.

관문 앞 깊이 4.5m의 회전 공간은 담장·건물·돌 모두에서 검사한다. 경로가 우회해서 존재한다는 이유만으로 입구 앞 벽을 허용하지 않는다. PCG는 통로·출입구·목표·벽과 관문 여유를 제외한 점만 받아 기존 자연석을 인스턴싱한다. L자 벽의 빈 부분이나 ISM 인스턴스 사이의 공간을 막힌 것으로 오인하지 않도록 최종 판정은 실제 UCX 충돌체의 중첩 검사로 한다.

진입·탈출의 기존 좌표, 목표 ID/적 구성과 129개 건물 화재 부위는 보존한다. 기존 건물의 72cm/56.16cm 계단과 툇마루를 그대로 연결하며, 120cm ENV 계단을 높이에 맞지 않게 끼워 넣지 않는다. 연결에 실패한 정의는 진단과 함께 거부하며 임의의 다른 시드로 바꾸지 않는다.

2026-12-09 사용자 피드백: 관문 개구 자체가 통행로를 보여주므로 접근 길에 반복 배치했던 폭 5.8m의 `GT_PavingBay` 석재 포장을 제거한다. 주변의 기존 흙바닥이 관문 아래까지 이어진다. `LanePaving` 설정·필수 조건·메시 생성은 제거하고, 예약 경로는 장식 제외/출입 연결 검사와 에디터의 **Show Connections**에서만 사용한다. 실제 보행을 지지하는 기존 바닥과 관문·담장·건물은 유지한다.

포장 제거 검증: UE 5.8.3 Editor 빌드 통과 (`Saved/Logs/GatePavingRemovalBuild.log`). `ConfigureLayoutRules.py`로 저장한 뒤 새 프로세스의 기존 `InspectLayoutRules.py`를 통과했다 (`Saved/Logs/ConfigureGatePavingRemoval.log`, `InspectGatePavingRemoval.log`). 9개 시드 재현성, 3개 접근 방향의 목표·귀환·15개 연결점과 양쪽 관문 직접 통과 경로를 유지한다. 관문 화재 부위는 8개, 장식은 28개이며 시드 0의 생성 메시 수는 포장 3개가 빠져 86→83개다. 검토 오류 0, 기존 맵 전환 Recast/CrowdManager 경고 1이다. 최신 [LayoutRulesReview.json](./LayoutRulesReview.json)에 결과를 반영했다.

2026-12-09 15:02 KST에 포장 제거 버전의 시드 1 플레이 창 하나를 열었다 (`Saved/Logs/GatePavingRemovalPlay.log`). 최신 NavMesh와 필수 목표 등록 뒤 정상 시작했고 실제 관문 화면에서 회색 사각 포장 없이 흙바닥이 이어지는 것을 확인했다. 에이전트는 플레이 입력을 주입하지 않았으며 사용자 직접 확인용 창을 유지했다.

## 검증

- UE 5.8.3 `ProjectWEditor Win64 Development` 최종 빌드 통과: `Saved/Logs/LayoutRulesFinalBuild.log`.
- 새 에디터 프로세스의 저장본 검토: [LayoutRulesReview.json](./LayoutRulesReview.json), `Saved/Logs/InspectLayoutRules.log`. 음수·int32 경계를 포함한 9개 시드에서 건물·구조물과 실제 PCG 인스턴스를 재생성해 동일 형상을 확인했다. 세 건물의 위치는 각 시드마다 달라지고, 외곽 모서리는 16~18개다. 각 시드의 두 관문 앞 공간은 실제 충돌 검사에서 비어 있다. 고정 건물 입력도 두 시드에서 유지됐다.
- 기존 진압 전용 차단 검토는 아래의 **이전 구현 기록**이다. 최신 검토에서는 실제 PCG 완료 뒤 현재 기하의 NavMesh로 목표 7곳·4개 출입구·안마당·대문·귀환과 양쪽 관문 개구의 직접 통과를 확인한다. 결과는 같은 JSON의 `suppression_gate_removed`와 `inner_crossing`/`outer_crossing`에 기록한다.

이전 구현 기록(인위적 차단 제거 전):

| 시드 | 중문 화재 닫힘 → 안마당 | 열린 중문 → 안마당 | 시민 → 탈출 |
| --- | ---: | ---: | ---: |
| 0 | 102.30m | 91.38m | 100.50m |
| 1 | 83.65m | 66.74m | 83.05m |
| 2 | 52.22m | 35.45m | 51.00m |

진입 `(-1770,-700,96)`, 탈출 `(-1770,-700,8)`/`First_EntryExit`, 필수 목표 ID 4개, 근접 2/FireBolt 원거리 1, 건물 화재 부위 70/35/24개, 기존 테스트 맵 SHA-256·거점 게시판/출동 포탈·미션 행을 보존했다. 소스 모듈의 임포트 경로는 읽기만 하며 `Content/Assets`를 강제 추가하지 않았다. 기존 지원 바닥/내비게이션 범위만 확장해 한 구역의 꺾인 외곽을 수용한다.

에디터 렌더로 시드 0/1의 전체 배치와 내부 중문을 직접 확인했다. `Saved/LayoutRulesReview/01-compound-seed-0.png`, `02-compound-seed-1.png`, `03-inner-gate.png`. 작은 문루는 기존 3m 보·기둥·지붕 조립이며 문루 전체의 조사 경계는 약 10.92×9.44×7.86m다. 최종 구성 commandlet 오류/경고 0, 저장본 검토 오류 0·기존 맵 전환의 Recast/CrowdManager 경고 1이다. 자동 전투·목표 완료·쿠킹·패키징은 실행하지 않았다.

작성은 `ConfigureLayoutRules.py`, 저장본 검토는 `InspectLayoutRules.py`, 외관 렌더는 `CaptureLayoutRules.py`다. 이전 전체 블록아웃 작성 도구를 사용할 때는 마지막에 `ConfigureLayoutRules.py`를 실행한다. 실제 진압·교전·시야 가림과 탈출 완주는 사용자 단일 플레이 확인 대상이다.

## 단일 플레이 시작

관문·목재 소품의 가연성 추가와 후속 파괴 경계는 [GateFire.md](./GateFire.md)를 따른다.

2026-12-09 **09:16:50(KST)**, 시드 1의 첫 미션을 `UnrealEditor -game` 창 하나로 시작했다. `Saved/Logs/LayoutRulesPlay.log`에서 무작위 건물 3개/외곽 16개 모서리 생성 → PCG 장식 완료 → 현재 NavMesh 빌드 → 출입구·대문 등 12개 지점 및 목표 7곳의 완전 경로 → 필수 목표 0/4 등록 → MissionLoop Started를 확인했다. 창 목록과 실제 화면에서 게임 창 1개, 플레이어와 체력 100/100·목표 0/4 HUD를 확인했다. 입력은 주입하지 않고 사용자 확인용으로 유지했다. 실제 한 판 완료를 주장하지 않으며 추가 플레이 창·쿠킹·패키징은 실행하지 않았다.
