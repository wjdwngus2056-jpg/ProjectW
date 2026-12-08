# 첫 미션 구역 조합 — 2026-12-08

기준: `develop fd8e2f8`, `feature/first-mission-zone-composition`, 설치된 UE **5.8.3** (CL 58210709). 첫 미션 한 장만 대상으로 한다. 기존 진입/탈출, 필수 목표 ID, 근접 2체와 FireBolt 원거리 1체, 선택 진압 지름길과 항상 가능한 우회는 유지한다.

## 구현 전 비교

| 방식 | 편집/실행 특성 | 이번 선택 |
| --- | --- | --- |
| Level Instance | 여러 Actor를 별도 Level로 재사용하고 문맥 안에서 편집. Epic의 City Sample/Valley of the Ancient 사용 사례. 비 World Partition에서는 별도 스트리밍 관리 필요 | 큰 구역·독립 gameplay 묶음의 후속 후보. 현재 작은 비분할 맵에는 로딩/참조 준비 경계를 추가할 이익이 적음 |
| Packed Level Actor | 시각 중심 정적 구성을 ISM 계열로 묶는 최적화 방식 | 소수 블록아웃의 개별 치수·충돌 편집이 우선이므로 보류 |
| Blueprint 구역 | StaticMeshComponent를 Blueprint 뷰포트에서 수정하고 여러 인스턴스에서 재사용. 별도 Level 스트리밍 없이 배치 가능 | **채택**. 기존 중앙 가옥/골목, 마당 모퉁이, 북쪽 우회 구역을 메시 컴포넌트로 묶고 조합별 Target Point로 이동/회전 |

구역은 외형·충돌만 소유한다. 기존 목표 Actor와 전투/가연성 상태는 유지하고 `AWMissionSeedLayout`이 동일 시드로 구역과 목표 배치를 함께 선택한다. 완전 무작위 연결 대신 세 개의 명시적 조합을 지원하며 조합 목록/ID가 같을 때 재현된다. 기존 기획에 난이도·시간·성공 규칙을 추가하지 않는다.

## NavMesh와 시작 경계

`Static`은 저장된 고정 기하에 적합하다. `Dynamic Modifiers Only`는 이미 생성된 면의 통로 modifier 갱신에 적합하며 새로운 지형으로 보행면을 다시 생성하지 않는다. 구역 이동으로 벽과 통로가 바뀌는 첫 미션에는 **Dynamic**을 사용한다. 다른 미션/전역 기본값은 유지한다. 화재 통로는 기존 Null modifier 개폐를 계속 사용한다.

순서는 **조합 검증 → 구역/목표 Actor 이동 → Actor BeginPlay와 내비게이션 등록 반영 → 현재 기하의 전체 NavMesh 빌드 완료 및 dirty/lock 해소 확인 → 고정 진입점에서 구조·지정 적·가연물·탈출까지 완전 경로 확인 → 필수 목표 등록 → 선택 진입 연출 → 플레이 개방**이다. 준비 중 입력·AI·연소를 멈추고 실패/시간 초과는 기존 실패 결과와 거점 복귀로 연결한다. 저장본 NavMesh의 경로를 지형 이동 후의 증거로 사용하지 않는다. 작은 현장 한 번의 시작 빌드는 동기 완료시키며, 이후 통로 갱신은 엔진의 동적 갱신을 사용한다.

## 출처와 엔진 대조

- [Epic Level Instancing](https://dev.epicgames.com/documentation/en-us/unreal-engine/level-instancing-in-unreal-engine): 편집 흐름, City Sample/Valley of the Ancient 사례와 비분할 맵 스트리밍 특성 비교. 샘플 다운로드·실행은 하지 않았다.
- [Epic Blueprint Editor Viewport](https://dev.epicgames.com/documentation/unreal-engine/components-mode-viewport-in-the-blueprints-visual-scripting-editor-for-unreal-engine): 재사용 구역의 컴포넌트 외형·충돌·상대 Transform 편집.
- [Epic Modifying the Navigation Mesh](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine): Dynamic / Dynamic Modifiers Only 비교 및 Blueprint 이동 기하 예제. 페이지에서 제공하는 `LevelModNavigation` 샘플은 참고 범위이며 다운로드/실행하지 않았다.
- [Epic Content Examples](https://dev.epicgames.com/documentation/en-us/unreal-engine/content-examples-sample-project-for-unreal-engine): NavMesh 예제 및 Blueprint 구성 예제 안내를 검토했다.
- 웹 문서는 현재 5.9로 표시되고 `application_version=5.8` URL은 조회 실패했다. API 근거는 설치된 **5.8.3**의 `KismetEditorUtilities.h` (`HarvestBlueprintFromActors`), `NavigationData.h` (`RuntimeGeneration`, `EnsureBuildCompletion`), `NavigationSystem.cpp` (`Build`, `IsNavigationBeingBuiltOrLocked`)와 대조했다. `Build()`는 등록 후보 처리·RebuildAll 뒤 빌드 완료를 기다리며, 잠금 상태에서는 빌드를 거부한다. pending dirty 영역과 빌드 잠금도 별도로 확인한다.

## 검증 기록

구현/빌드/에셋 검토 결과와 사용자 플레이 대기는 완료 시 이 절에 기록한다. 자동 전투·자동 목표 완료·반복 플레이·쿠킹·패키징은 이번 절차에 포함하지 않는다.
