# 첫 미션 고정 블록아웃 — 2026-12-08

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

저장본 검토는 `InspectFirstMission.py`에서 진행한다. 자동 플레이·새 자동화 테스트 묶음·쿠킹·패키징은 실행하지 않는다. 플레이 성공과 사용성은 사용자 한 창의 직접 플레이 결과로 확정한다.
