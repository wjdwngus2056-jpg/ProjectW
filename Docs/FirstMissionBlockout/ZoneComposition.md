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

UE 5.8.3 `ProjectWEditor Win64 Development` 최종 빌드 통과 (`Saved/Logs/ZoneCompositionFinalBuild.log`). 핵심 C++ 선언·판정·대기/정리 주석을 한국어로 확인했다. 새 Runtime 모듈·최상위 소스 폴더·GAS·온라인 기능은 추가하지 않았다.

새 프로세스에서 `InspectZoneComposition.py`를 실행해 저장된 Blueprint 세 개(메시 9/2/16개), 세 조합의 구역 3개·목표/가연물 7개 참조와 실제 배치 경로를 확인했다. 모든 조합에서 현재 기하를 다시 빌드한 뒤 7개 대상과 시민→기존 탈출점의 완전 경로를 확인했다. 기록은 [ZoneCompositionReview.json](./ZoneCompositionReview.json)이다.

| 조합 | 같은 진입→골목 도착점, 불타는 통로 | 열린 통로 | 같은 마당 두 점 사이 |
| --- | ---: | ---: | ---: |
| Courtyard | 36.254m | 20.206m | 13.377m |
| NorthLane | 36.296m | 20.206m | 12.380m |
| SouthLane | 36.898m | 20.206m | 12.238m |

길이뿐 아니라 동일 마당 좌표의 중간 경로점도 달라진다. 기본 조합은 `(950,-114)`, 북쪽 조합은 `(513,57)`, 남쪽 조합은 `(1102,323)`의 모퉁이를 지난다. 목표 위치 변화만으로 동선 차이를 주장하지 않는다. 열린 통로는 저장하지 않는 검토 월드에서 `bStartsBurning`을 바꾸고 기존 `OnConstruction`/컴포넌트 재등록으로 연 **에디터 미리보기**다. 실제 물 스킬의 진압·재발화·AI 이동 성공을 증명하지 않는다.

동일 선택 API를 11개 시드(음수/int32 경계 포함)와 역순 후보 배열에서 조회해 결과 일치를 확인했다. 재현 시드 `0→Courtyard`, `4→NorthLane`, `17→SouthLane`. 목표 ID 4개·선행 조건 없음·근접 2/FireBolt 원거리 1·탈출 ID/좌표·기존 테스트 맵 SHA-256·거점 게시판/선택 포탈과 미션 행 보존을 확인했다. 검토 commandlet은 오류 0, 맵 전환의 기존 `UCrowdManager/RecastNavMesh` 경고 1로 종료했다.

첫 저장본 검토에서 Python 구조체 배열 순회의 수정값이 원래 배열에 반영되지 않아 `ZoneMoves`가 비어 있음을 발견했다. 명시적인 구조체 복사/갱신 배열 저장으로 수정하고 재로딩 검사를 통과했다. 통로 비교도 modifier 값만 바꿔 남는 octree 캐시 대신 기존 Actor 재구성/재등록을 사용했다. 검사를 완화해 통과시키지 않았다.

자동 전투·자동 목표 완료·반복 플레이·새 자동화 테스트 묶음·쿠킹·패키징은 실행하지 않았다. 실제 한 판과 전투 체감은 사용자 직접 플레이 확인 대상이다.

### 단일 플레이 시작 확인

2026-12-08 **21:42(KST)**, 시드 `17`의 첫 미션을 `UnrealEditor -game` 플레이 창 **하나**로 열었다. 새로 실행한 창 목록도 ProjectW 게임 창 1개였다. `Saved/Logs/ZoneCompositionPlay.log`에서 `Placed / SouthLane / Zones=3 / Subjects=7` → 현재 NavMesh 빌드 → 대상 7곳 `Complete=1` → `Ready ... navigation verified before objective registration` → `Prepared ... Progress=0/4` → `MissionLoop Started` 순서를 확인했다. 진입/탈출의 같은 투영점은 이미 도달한 위치로 처리하며, 에디터 검토는 시민에서 탈출까지 돌아오는 실제 경로도 검사했다.

게임 입력은 주입하지 않았다. 21:42:30에 게임 창이 닫혀 `UGameEngine::Tick.ViewportClosed`의 상태 0 정상 종료를 기록했다. 이후 창을 다시 열거나 플레이를 반복하지 않았다. 종료 전에 화면 캡처를 마치지 못했으므로 실제 화면 가림·진압·전투·탈출/귀환 완주를 확인했다고 주장하지 않는다. 사용자 직접 플레이 결과는 대기 상태다.

## 에디터 편집과 재현

- `Content/Mission/FirstMission/Zones/BP_Zone_Alley`, `BP_Zone_Courtyard`, `BP_Zone_Detour`의 Blueprint 뷰포트에서 메시·재질·상대 위치/크기·충돌을 편집한다. 외부 임포트 에셋은 추가하지 않았다. 모두 **테스트용 임시 블록아웃**이다.
- `L_FirstMission_Blockout`의 `FM_SeedLayout > Variants > ZoneMoves`는 구역 인스턴스와 조합별 Target Point를 연결한다. Outliner의 `FirstMission/45_SeedPlacement/<조합>/Zones`에서 조합의 배치를 편집한다. 기존 `Moves`는 구조·지정 적·가연물 배치이며 목표 Actor와 원거리 장착을 보존한다.
- 첫 미션의 RecastNavMesh `Runtime Generation=Dynamic`을 유지한다. 진입점·탈출점은 고정한다. 조합 추가/외형 수정 후에는 실제 최신 기하로 경로를 다시 검사한다. 실패 구성은 임의의 다른 시드로 교체하지 않고 실패 결과로 돌아간다.
- 최초 변환은 `ConfigureZoneComposition.py`, 저장본 검토는 `InspectZoneComposition.py`. 일반 외형 편집에는 생성 스크립트를 다시 실행할 필요가 없다. 기존 전체 블록아웃/시드 구성 도구도 구역 작성 호출을 이어가며, 전체 구성 도구는 원거리 적 장착을 보존한다.
- 한 창에서 직접 재현할 URL: `/Game/Level/L_FirstMission_Blockout?MissionId=Mission_FirstCourtyard?MissionSeed=17`. 정상 게시판 출동은 기존 새 시드 발급을 유지한다.
