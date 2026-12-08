# 첫 미션의 기존 모듈 건물 조합 — 2026-12-09

기준: `feature/first-mission-zone-composition d1cbd28`, UE 5.8.3. 사용자가 확인한 부위별 화재를 유지하면서, 이미 모델링된 지붕·기둥·벽을 재조합해 첫 미션에서 다양한 외형을 직접 확인한다. 범위는 현재 첫 미션 한 장이다.

## 구현 전 비교와 선택

- [Epic Components](https://dev.epicgames.com/documentation/en-us/unreal-engine/components-in-unreal-engine): 건물은 편집 가능한 StaticMeshComponent 그룹으로 만들고, 별도 건물 Blueprint를 구역의 ChildActorComponent로 재사용한다. 구역 이동 시 건물도 함께 이동하며 화재 상태는 각 건물 Actor의 메시 부위에 연결한다. 동일 종류를 새 위치에 배치해도 하나의 원본 BP를 편집할 수 있다.
- [Epic Static Mesh Collision](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-collisions-with-static-meshes-in-unreal-engine): 기존 모델의 UCX 단순 충돌과 문틀 개구부를 재사용한다. 보이는 바닥·벽·기둥이 보행을 결정하며 감춘 블록아웃 덩어리를 남기지 않는다. 지붕은 기존처럼 스킬 쿼리를 받고 보행/카메라 충돌은 무시한다.
- [Epic Custom Primitive Data](https://dev.epicgames.com/documentation/unreal-engine/storing-custom-data-in-unreal-engine-materials-per-primitive): 새 그을림 부모 재질은 기존 PBR 텍스처·노멀·금속·발광을 보존한 복제본으로 만든다. 원본 에셋은 수정하지 않고 부위별 CPD 0/1/2를 재사용한다.
- 웹의 현재 표시는 5.9다. 실제 작성 API는 설치된 5.8.3의 `SubobjectDataSubsystem.h` (`AddNewSubobject`, `DeleteSubobjects`), `ChildActorComponent.h`, `EngineTypes.h` (`FComponentReference`)와 대조했다. 새 런타임 시스템/모듈이나 물리 붕괴는 추가하지 않는다.

## 콘텐츠와 배치 원칙

기존 `Content/Assets/SobanggunBuildings/SideWingKit`의 3m 반복 규격과 부재를 재사용해 툇마루 가옥·점포형 건물·작은 창고를 만든다. 앞의 가옥에는 낮은 부속채를 조합한다. 모듈의 원본 텍스처와 조선풍 실루엣을 유지한다. 외부 모델 임포트·`Content/Assets` 강제 Git 추가·원본 모델 변경은 하지 않는다. 재사용하는 원본 키트는 기존 Git 제외 정책을 유지하므로 해당 로컬 에셋을 갖춘 작업 환경이 필요하다.

새 게임플레이 조립 BP와 그을림 재질은 `Content/Mission/FirstMission`에 저장한다. 기존 세 구역 Actor·시드 후보·목표 Actor/ID·진입/탈출점은 유지한다. 실제 최신 기하의 세 조합 모두에서 목표·귀환·진압 지름길과 서로 다른 경로를 확인한 뒤 한 플레이 창에서 사용자 검토를 준비한다. 부분 파손·붕괴·새 상호작용/목표는 범위 밖이다.

## 결과

기존 구역의 Actor·피벗·세 조합의 참조를 유지하고 아래 건물 BP를 ChildActorComponent로 포함했다. 구역에는 가연성 상태를 남기지 않고 건물 Actor가 자신의 메시 부위 상태를 소유한다.

| 에셋 | 외형 | 메시 / 화재 부위 |
| --- | --- | ---: |
| `BP_FM_CourtyardHouse` | 3칸 툇마루 가옥과 낮은 1칸 부속채 | 88 / 70 |
| `BP_FM_PorchStore` | 2칸 툇마루 점포, 비대칭 출입구/창 | 44 / 35 |
| `BP_FM_CompactWarehouse` | 마루·지붕 깊이를 줄인 2칸 창고 | 33 / 24 |

세 건물은 `Content/Mission/FirstMission/Buildings`에서 별도로 드래그해 재사용할 수 있다. Components의 `Main_*`, `Annex_*`, `Store_*`, `Warehouse_*` 그룹에서 부재를 수정한다. 미션 구역의 `Building` ChildActorComponent는 해당 건물 BP를 참조한다. 원본 키트의 실제 UCX 충돌을 사용하며 기존 블록아웃 건물의 메시/화재 상태는 제거했다. 기단·계단·벽은 비가연, 목재 바닥·보·기둥·문·지붕은 총 129개 독립 화재 부위다. 부분 파손·붕괴는 추가하지 않았다.

그을림용 부모와 11개 부재별 인스턴스는 `Materials/Modular`에 저장했다. BaseColor/Roughness/Normal/Metallic 텍스처를 원본과 대조했으며 발광도 원래 연결에 그을림 발광을 더한다. 원본 모델·재질·텍스처 및 `Content/Assets` 제외 규칙은 보존한다.

## 검증과 남은 사용자 확인

- UE 5.8.3 `ProjectWEditor Win64 Development` 빌드 통과 (`ModularBuildingsBuild.log`). 변경한 C++은 에디터의 기존 부위 상태 정리 보조뿐이다. 비 Scene 상태 노드에 Python의 자식 승격 삭제를 적용할 때 남는 노드를 발견해, `ClearSurfaceBindings`에서 직접 SCS 노드를 제거하도록 수정했다. 최종 작성 commandlet은 오류/경고 0으로 완료했다.
- 새 프로세스에서 세 건물 참조·165개 메시·129개 부위/표현의 고유 연결, 원본 텍스처 유지, 불연 벽·돌, 지붕 보행/카메라 무시와 스킬 충돌, 새 인스턴스의 기본값을 확인했다. 구역의 이전 화재 상태가 남지 않는 것도 검사했다. [ModularBuildingsReview.json](./ModularBuildingsReview.json).
- 하위 건물을 포함한 현재 기하로 NavMesh를 다시 빌드해 세 조합 모두의 목표/가연물/귀환 경로, 지름길 개폐와 다른 동선을 확인했다. 같은 골목 두 점의 닫힌/열린 경로는 Courtyard **33.14/20.21m**, NorthLane **33.18/20.21m**, SouthLane **34.49/21.38m**다. 기존 목표 ID 4개·근접 2/원거리 1·진입/탈출과 거점 게시판/포탈 및 기존 테스트 맵 SHA-256을 보존했다. 검토 오류 0, 기존 맵 전환의 `UCrowdManager/RecastNavMesh` 경고 2회.
- 게임을 시작하지 않은 D3D12 에디터 렌더 4장을 실제로 열어 전체 배치와 가옥·점포·창고의 외관을 확인했다. `Saved/ModularBuildingReview/{01-overview,02-courtyard-house,03-porch-store,04-compact-warehouse}.png`. 카메라/검토 월드는 저장하지 않았다. 초기 배치 렌더이며 전투 중 가림과 화재 연출/플레이 성공의 근거가 아니다.
- 신규 자동화 검사 묶음·자동 전투·자동 완료·쿠킹·패키징은 실행하지 않았다. 이전 화재 공통 검사는 변경하지 않았다. 전체 블록아웃 생성 도구의 현재 건물 작성 경로와 기존 부위 검사 도구의 위임도 갱신했으며, 전체 맵 초기 재생성은 이번 검증에 실행하지 않았다.

## 작성/재현

`ConfigureModularBuildings.py`와 추적하는 `ModularBuildingKit.json`은 기존 3m 모듈 규격의 작성 도구다. 만들어진 건물 BP가 있으면 제작자가 편집한 부재를 덮어쓰지 않는다. 구역의 `ZoneRootLocation` 메타데이터는 재생성 때 외형의 경계 중심으로 피벗/지면 높이를 다시 맞추지 않게 한다. 저장본 검사는 `InspectModularBuildings.py`, 외관 렌더는 `CaptureModularBuildings.py`다. 에디터 렌더의 비동기 캡처는 `-ExecCmds="py ..."`로 실행하며, 스크립트가 끝나자마자 종료하는 `-ExecutePythonScript`와 구분한다.

시드 `0`의 `Courtyard` 구성으로 플레이 창 **하나**를 열었다. 시작 로그에서 구역 3개/대상 7개 배치 → 현재 지형의 경로 검증 → 필수 목표 4개 등록 → 미션 시작을 순서대로 확인했다. 실제 플레이 화면에 새 가옥과 부위별 화염이 표시된다. 입력은 자동 주입하지 않았으며 창을 사용자 확인용으로 유지했다. 한 판의 건물 가림, 실제 진압 조작, 교전과 탈출 체감은 사용자 플레이 확인 대상이다. 시작 로그는 `Saved/Logs/ModularBuildingsPlay.log`다.
