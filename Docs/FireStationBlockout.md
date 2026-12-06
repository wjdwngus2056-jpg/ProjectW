# FireStation 관청 목업

제작일: 2026-12-06 · UE 5.8.3 · 검토용 그레이박스 v2

`/Game/Level/L_Prototype_FireStation`에 조선풍 관청을 연상시키는 기본 도형을 배치했다. 정식 한옥 모델링이나 절차적 생성 구현이 아니라 공간 크기·기능 배치·쿼터뷰 시야를 확인하기 위한 목업이다.

- 약 38×34m 대지에 본청, 장비동, 대기동, 중앙 마당, 대문과 담장을 둔다.
- 본청은 약 19×8.2m, 양옆 건물은 각각 13.5×5.2m다. 지붕 돌출부는 별도다.
- 본청의 기단은 1.8m, 지붕 최고점은 9.25m다. 양옆 동은 6.2m, 2층 문루는 8.35m로 두어 본청을 중심으로 읽게 한다.
- 기존 임무 패널은 본청 앞 게시판, 출동 포탈은 대문 안쪽 청록 바닥 표식 위치로 옮겼다.
- 시작 위치는 마당 안쪽이다. 우물은 조형만 있으며, 한쪽 여백은 향후 시설을 검토할 공간으로 비워 뒀다.
- 기존 GameMode, `Mission_Test`, 포탈의 선택 미션 출동 설정을 유지한다.

## 편집

Outliner의 `Blockout_Gwancheong` 아래에서 건물별 폴더를 선택한다. 벽·기둥·지붕·계단은 개별 StaticMeshActor이므로 직접 이동하거나 크기를 조정할 수 있다. 목업 전용 단색 머티리얼은 `/Game/Level/Blockout/Materials`에 있다.

`Scripts/ConfigureFireStationBlockout.py`는 에디터 Python 또는 PythonScript commandlet에서 초기 배치를 재생성한다. 실행 시 `Sobanggun.FireStation.Blockout.V1` 태그의 도형을 교체하므로, **도형을 수동 조정한 후 재실행하면 그 조정은 초기 배치로 돌아간다.** 사용자 추가 액터는 해당 태그가 없으면 보존된다. Python·EditorScriptingUtilities 플러그인은 실행 인자로만 활성화했으며 프로젝트 플러그인 설정은 바꾸지 않았다.

첫 실행 전 맵 사본은 `Saved/FireStationBlockout/Before/L_Prototype_FireStation.umap`, 배치 기록은 `Saved/FireStationBlockout/BuildAudit.json`에 있다.

## 제작 기준과 확인 범위

Epic의 [Blockout and Asset Production](https://www.youtube.com/watch?v=R5TsbnW4fk8) 흐름을 참고해 기본 도형 단계에서 건물 규모와 동선을 먼저 검토한다. 기존 설정을 가진 기능 액터를 유지하고, [EditorActorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/EditorActorSubsystem?application_version=5.8)으로 도형을 배치한 뒤 [LevelEditorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LevelEditorSubsystem)으로 현재 레벨만 저장한다. 새로운 Runtime 코드나 모듈은 추가하지 않았다.

배치·저장 스크립트는 오류·경고 없이 완료했으며 v1은 목업 도형 121개, v2는 236개를 생성했다. 기존 미션 ID·출동 설정·GameMode를 저장 직전에 확인했다. 지붕과 바닥 표식은 충돌을 끄고, 벽·기단은 카메라 채널을 무시하도록 두었다. 계단은 20cm 단차이며 현재 캐릭터의 최대 보행 단차는 45cm다. 캐릭터와 카메라의 기본값은 변경하지 않았다.

직접 플레이에서 마당 크기, 양옆 건물의 시야 가림, 게시판 접근과 출동을 확인한다. 사용자 검증용 플레이 창 하나에서 결과를 받아 후속 조정한다. C++ 변경이 없어 재빌드는 필요하지 않으며, 자동화 테스트 추가·쿠킹·패키징은 이번 범위에 포함하지 않는다.

## 2026-12-06 회전 보정

초기 저장본에서 Python `Rotator`의 위치 인자 순서를 C++과 동일하게 사용해 지붕·양옆 건물의 회전축이 어긋났다. 생성 스크립트는 `pitch`·`yaw`·`roll` 이름을 명시하도록 수정했다. 기존 맵에도 도형 57개의 회전을 보정해 저장했으며, 건물 위치와 크기·기능 액터·머티리얼은 보존했다. 세 동과 대문의 지붕 면 8개를 포함해 회전값을 확인했고 수정 스크립트는 오류·경고 없이 완료했다.

보정 직전 맵은 `Saved/FireStationBlockout/BeforeRotationRepair`, 보정 내역은 `Saved/FireStationBlockout/RotationRepair.json`에 남겼다.

같은 날 양옆 건물의 출입구가 외곽 담장을 향하는 문제도 수정했다. 각 기단 중심으로 해당 건물의 부품 22개씩 총 44개를 180도 돌려 문·마루·계단이 중앙 마당을 향하게 했다. 장비동은 Yaw -90도, 대기동은 +90도이며 생성 스크립트에도 같은 방향을 반영했다. 건물 중심과 크기는 유지했고, 두 동의 정면 보와 계단이 마당 쪽에 있는지 확인했다. 보정 전 맵은 `Saved/FireStationBlockout/BeforeWingFacingRepair`, 내역은 `Saved/FireStationBlockout/WingFacingRepair.json`에 있다.

## 2026-12-06 관청 분위기 보강 v2

사용자가 제공한 관청 문루 참고 이미지와 본청을 높고 크게 두자는 요청을 반영했다. 세 동과 중앙 마당의 연결은 유지하고, 본청은 높은 석축과 폭 7m의 중앙 계단 9단으로 강조했다. 양옆 동은 마당을 향하는 방향을 유지했다. 입구는 석재 기둥 사이 세 통로, 상층 난간과 북이 있는 문루로 바꿨으며 본청보다 낮게 뒀다. 기둥의 붉은색과 녹청색 보·공포 덩어리, 두 경사로 표현한 들린 처마는 실루엣과 색 구분을 위한 목업이다. 단청 문양·기와 세부·현판과 조직 문장은 정식 아트로 확정한 것이 아니다.

본청 기단 180cm, 지붕 최고점 925cm, 문루 835cm, 양옆 동 620cm를 배치 기준으로 쓴다. 시작 위치는 마당 중앙 쪽 `(-150, 0, 94)`로 옮겼다. 미션 게시판·출동 포탈과 게임 규칙은 유지한다. [Epic 레벨 블록아웃 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/designer-01-project-setup-and-level-blockout-in-unreal-engine)의 규모·높낮이·시선 유도 기준을 참고했다.

수정 전 맵은 `Saved/FireStationBlockout/BeforeAuthorityPass`에 있다. 실제 수정한 목업 캡처와 참고 이미지, 생성 프롬프트 및 컨셉 결과는 `D:/MyProject/artifacts/sobanggun-gwancheong-authority-20261206/v002`에 정리한다. 컨셉 이미지는 모델링 형태·재질 참고이며 정확한 치수는 Unreal 목업을 기준으로 한다.

사용자의 Esc 입력으로 에디터 조작이 중단되어, 문루 깃발이 지붕 위로 튀어나오지 않게 높이를 낮추는 마지막 보정은 생성 스크립트에만 반영했다. 현재 맵의 깃발 위치 보정과 직접 플레이 확인은 남아 있다.

## 마당 동선과 높낮이 목업 v3

기존 맵에 쿼터뷰 시안의 동선을 적용했다. 문루부터 본청 첫 계단까지 폭과 각도가 조금씩 다른 돌을 두 줄로 배치하고, 마당 중간에서 우물 옆을 돌아 장비동 정면으로 이어지는 짧은 길을 냈다. 장비동 계단 앞의 디딤터는 12cm 높이다. 문루 옆 낮은 돌수로, 게시판 위 처마, 따뜻한 햇빛으로 공간의 쓰임과 경계를 표시한다.

기존 본청·문루·양옆 건물과 `PlayerStart`, 미션 게시판, 출동 포탈의 배치를 바탕으로 마당을 수정했다. 돌길·수로·게시판 처마는 표시용이며, 디딤터는 걸을 수 있다. 에디터 검토 구도는 피치 -45°, 요 35°로 저장했다. 실제 플레이 화면은 플레이어 블루프린트의 카메라 설정을 따른다.

`Scripts/RefineFireStationCourtyard.py`는 현재 거점에서 마당 부품만 갱신한다. 기존 돌길 액터를 재사용하고, 추가 부품은 `Sobanggun.FireStation.Courtyard.V3` 태그로 표시한다. 적용 전 맵 사본은 `Saved/FireStationBlockout/BeforeCourtyardPass`, 배치 기록은 `Saved/FireStationBlockout/CourtyardAudit.json`에 있다. 기본 생성 스크립트로 거점을 재생성했다면 마당 스크립트를 다시 실행해 주 동선과 우물 위치를 맞춘다.

시안의 동선과 높낮이는 [거점 플레이 시점 시안](D:/MyProject/artifacts/sobanggun-gwancheong-authority-20261206/v003/courtyard-gameplay-camera-v003.png)을 참고했다. [Epic 레벨 블록아웃 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/designer-01-project-setup-and-level-blockout-in-unreal-engine)의 규모·가림·시선 유도 기준을 적용했다.

첫 플레이 화면의 카메라를 보정했다. `BP_PlayerCharacter` 스프링암의 검토값은 피치 -45°, 요 -35°, 롤 0°, 길이 14m, 카메라 시야각 80°다. 스프링암은 월드 기준 회전을 사용하므로 캐릭터가 조준할 때 화면 방향을 고정한다. 이 값은 같은 플레이어 블루프린트를 사용하는 미션에도 적용된다. 캐릭터 블루프린트의 보정 전 사본은 `Saved/FireStationBlockout/BeforeCameraPass`에 있다.
