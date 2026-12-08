# 첫 미션 고정 블록아웃 — 2026-12-08

후속 구역 조합의 구현 전 비교·선택과 검증 기록은 [ZoneComposition.md](./ZoneComposition.md)를 따른다.

부위별 발화·확산·진압과 점진적인 그을림 작업은 [SectionFire.md](./SectionFire.md)를 따른다. 부분 파손·붕괴는 후속 범위다.

기존 모델링 모듈을 조합한 실제 건물 배치는 [ModularBuildings.md](./ModularBuildings.md)를 따른다.

기준: `develop aed6127`, `feature/first-mission-blockout`, UE **5.8.3** (설치 엔진 Build.version 확인). 시작 시 작업 폴더 깨끗함.

목표는 작은 조선풍 골목·마당에서 구조, 지정 적 처치, 지정 탈출 수락, 거점 복귀를 실제 한 판으로 연결하고 이후 시드 배치의 기준 동선을 확보하는 것이다. 건물·적·시민·젖은 적재물·표식은 **테스트용 임시 표현**, 기존 HUD/결과 화면은 **테스트용 임시 UI**다. 시드 생성, 동료, 보스, 정식 아트와 신규 연출은 후속 범위다.

## 구현 전 조사와 선택 이유

- [Epic: Project Setup and Level Blockout](https://dev.epicgames.com/documentation/en-us/unreal-engine/designer-01-project-setup-and-level-blockout-in-unreal-engine): 기본 Static Mesh 도형의 실제 치수로 벽·통로·장애물을 먼저 만들고 Outliner 구역 폴더로 관리한다. 이 작은 고정 현장에서는 별도 생성 프레임워크나 외부 아트 없이 폭·대각선·모퉁이 시야를 조정하기 쉽다. 보여야 하는 문과 길에는 보이지 않는 경계벽을 두지 않는다.
- [Epic: Basic Navigation](https://dev.epicgames.com/documentation/en-us/unreal-engine/basic-navigation-in-unreal-engine): 충돌 기하에서 생성하는 Recast NavMesh와 NavMesh Bounds Volume을 사용한다. 현장 전체의 보행면을 감싸고 건물·모퉁이를 실제로 우회하는 완전 경로를 저장 전에 확인한다. 플레이어 이동과 AI 이동의 다른 판정을 임의 경유점으로 감추지 않는다.
- [Epic: Modifying the Navigation Mesh](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine): 고정 바닥·벽은 미리 빌드하고 **Dynamic Modifiers Only**로 화재 통로의 Null 영역만 변경한다. 진압 후 새 바닥을 생성할 필요가 없으며, 전체 기하를 동적으로 다시 빌드할 이유도 없다. 이 설정은 새 맵의 RecastNavMesh에만 적용한다.
- 웹의 버전 지정 URL(`application_version=5.8`)은 조회 오류가 났고 현재 문서는 5.9로 표시되었다. 따라서 실제 구현 API는 설치된 **UE 5.8.3**의 `ShapeComponent.h/.cpp`(bDynamicObstacle, SetAreaClassOverride), `NavModifierComponent.cpp` 및 프로젝트의 기존 `UWAIAssetBuilder::BuildPrototypeNavigation`과 대조한다. 다른 버전의 웹 설명을 5.8 검증 완료로 간주하지 않는다.

## 책임과 미션 연결

`AWFirePassage`는 기존 `AWFireSource`의 가연성 상태·물 스킬 명중·연소·재발화·표현을 재사용한다. 불이 남으면 보행 충돌과 Null 영역을 닫고, 완전 진압/완전연소 시 함께 연다. 물 볼트는 실제 적재물에 명중한다. 통로는 미션 목표가 아니며 목표 보고·탈출·UI를 호출하지 않는다. 기존 테스트 맵과 가연성 기본 클래스의 규칙은 보존한다.

새 미션은 별도 `Mission_FirstCourtyard` 행과 `L_FirstMission_Blockout` 맵을 사용한다. 진입/귀환 전 시퀀스는 기존 정의의 선택 참조를 그대로 사용하며 이번 고정 배치에는 미지정한다. 보상은 기존 테스트와 같은 임시 값이다.

## 배치·검증 기록

`ProjectWEditor Win64 Development` 최종 C++ 빌드 통과(2026-12-08). `AWFirePassage`의 핵심 선언·처리·정리는 한국어 주석으로 설명했다. 새 Runtime 모듈이나 최상위 소스 폴더는 추가하지 않았다.

저장본 검토는 `Scripts/FirstMissionBlockout/InspectFirstMission.py`에서 진행했다. 상세 결과는 같은 폴더의 `SavedContentReview.json`, 고정 좌표와 경로 점은 `LayoutSnapshot.json`에 보존한다.

| 항목 | 저장본 확인 |
| --- | --- |
| 고정 현장 | 보행 경계 약 38×24m, 중앙 가옥을 사이에 둔 골목과 우회로, 마당의 충돌 모퉁이 |
| 진입/탈출 | `(-1770,-700)`의 안전한 입구에서 출발하고 같은 지점에서 탈출 수락 |
| 구조 | `(250,-650)`의 시민 1명, 공용 즉시 구조와 목표 컴포넌트 사용 |
| 지정 적 | 마당의 근접 적 2체·화염 적 1체, 필수 목표 3개. 시작부터 구조/교전 순서 선택 |
| 진압 선택 | 불타는 적재물의 짧은 길 또는 가옥 반대편 우회. 진압 수량 목표 없음 |
| 내비게이션 | 닫힌 우회 **36.25m**, 열린 지형 **20.21m**, 약 44% 단축. 적 3체 및 모퉁이 대각선 완전 경로 확인 |
| 기존 테스트 | 맵 SHA-256 원본 일치, `Mission_Test`의 4개 목표와 구조 선행 조건 보존 |
| 거점 | 기존 테스트 패널·출동 포탈 보존, 포탈 옆 `FIRST MISSION [TEMP]` 패널 추가 |
| 선택 시퀀스 | 기존 정의의 `EntrySequence`/`ReturnSequence` 사용, 신규 콘텐츠는 미지정 |

열린 지형 수치는 저장하지 않는 검토 월드에서 통로 Actor를 제거한 경로 비교다. 실제 Water Bolt 진압→충돌 개방→AI 경로 갱신의 런타임 성공을 증명하지 않는다. 재점화 후보·속성 명중을 유지하도록 젖은 낮은 더미의 질의 충돌은 남기고 보행 충돌만 제거한다.

실제 에디터 화면을 기존 플레이어 카메라의 거리 1400cm·pitch -45°·yaw -35°·FOV 80°로 5개 위치와 전체 조감도에서 확인했다. 대각선 골목, 넓은 우회 모퉁이, 구조 지점, 마당 양쪽 이동면은 읽힌다. 검토 사진은 `Saved/FirstMissionReview/`의 임시 산출물이다. 플레이어 검토용 Actor는 첫 캡처에서 몸체 대신 그림자만 표시되어 캐릭터 가림/조작의 최종 판정 근거로 삼지 않는다. 화염의 실제 Niagara·전투 중 가림·AI 추격 읽기는 직접 플레이에서 확인할 항목이다.

검증용 JSON을 `Content`에 두었을 때 에디터가 DataTable 자동 임포트 창을 표시했다. 해당 임포트는 취소하고 작성 도구는 `Scripts/FirstMissionBlockout`, 기록은 `Docs/FirstMissionBlockout`으로 옮겼다. `.gitignore`는 이 두 하위 폴더만 추적하도록 예외를 두며 `Content/Assets` 제외는 유지한다. 이 과정의 자동 재임포트가 만든 무관한 `DT_SkillTree.uasset` 변경은 백업 후 원복하여 미션 PR에 포함하지 않는다.

자동 플레이·새 자동화 테스트 묶음·쿠킹·패키징은 실행하지 않았다. 저장본 검토 commandlet은 오류 0으로 통과했으며 맵 로드·종료의 기존 `UCrowdManager/RecastNavMesh` 경고는 남는다. 플레이 창을 열기 전 사용자가 화면 제어를 중단했고, **실제 한 판 완주는 미확인**이다. 2026-12-08 사용자가 커밋·푸시·PR·develop 머지를 명시적으로 요청하여 이 검증 한계를 PR에 기록한 뒤 통합한다. 플레이 성공과 사용성 완료는 이후 직접 플레이 결과로 별도 확정한다.

## 시드 기반 배치

- 배치 좌표는 레벨의 `Target Point`로 두고 `FM_SeedLayout`에서 배치 후보별로 연결한다. 첫 미션은 `DT_MissionDefinition`의 `SeedLayoutId`로 이 액터를 선택한다. 제작자는 에디터에서 후보 위치를 바꾸고 기존 목표 ID와 적 설정을 그대로 사용할 수 있다. [Epic의 Target Point 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/target-point-actors-in-unreal-engine)
- 마당, 북쪽 골목, 남쪽 골목 세 가지 배치를 정렬된 후보 ID와 `FRandomStream`으로 선택한다. 같은 후보 목록과 시드를 쓰면 같은 배치가 적용된다. 정상 출동 시 새 시드를 발급하고, 재현 시에는 맵 이동 옵션에 `?MissionId=Mission_FirstCourtyard?MissionSeed=4`처럼 정수 시드를 붙인다. 적용 결과는 `LogMissionPlacement`에 남는다. [Epic의 Random Streams 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/random-streams-in-unreal-engine)
- 고정 진입점에서 각 후보의 구조 대상·지정 적·가연물과 탈출점까지 이어진 경로를 기존 NavMesh에서 확인한다. 위치 적용이 끝나면 목표를 등록하고 미션을 시작한다. 지름길을 막는 가연성 적재물은 기존 자리를 유지한다. [Epic의 NavMesh 갱신 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine)

`ProjectWEditor Win64 Development` 빌드와 에디터의 후보 위치 21곳에 대한 경로 검사를 통과했다. 시드 `4`로 실행해 `NorthLane` 배치의 액터 7개 이동, 필수 목표 4개 등록, 미션 시작을 플레이 로그에서 순서대로 확인했다. 구조·전투·탈출까지 한 판 완주하는 플레이 확인은 남아 있다.

## 첫 미션 원거리 화염 적 — 2026-12-08

`feature/first-mission-ranged-enemy`에서 기존 `First_Threat02` 액터에 공용 파이어 볼트와 원거리 프로필을 장착했다. 근접 두 체·목표 ID·세 배치 참조·탈출 흐름을 유지한다. 구현 전 UE 5.8 조사, 편집 위치, 공용 실행 검증과 남은 유형별 확인 범위는 [RangedEnemy.md](./RangedEnemy.md), 재로딩/21개 경로 기록은 [RangedEnemyReview.json](./RangedEnemyReview.json)을 따른다. 실제 한 판 완주와 원거리 전투 체감은 직접 플레이 확인 대상이다.
