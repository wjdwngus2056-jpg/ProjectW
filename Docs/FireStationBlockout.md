# FireStation 관청 목업

제작일: 2026-12-06 · UE 5.8.3 · 검토용 그레이박스 v1

`/Game/Level/L_Prototype_FireStation`에 조선풍 관청을 연상시키는 기본 도형을 배치했다. 정식 한옥 모델링이나 절차적 생성 구현이 아니라 공간 크기·기능 배치·쿼터뷰 시야를 확인하기 위한 목업이다.

- 약 38×34m 대지에 본청, 장비동, 대기동, 중앙 마당, 대문과 담장을 둔다.
- 본청은 약 17.5×7.4m, 양옆 건물은 각각 13.5×5.2m다. 지붕 돌출부는 별도다.
- 기존 임무 패널은 본청 앞 게시판, 출동 포탈은 대문 안쪽 청록 바닥 표식 위치로 옮겼다.
- 시작 위치는 마당 안쪽이다. 우물은 조형만 있으며, 한쪽 여백은 향후 시설을 검토할 공간으로 비워 뒀다.
- 기존 GameMode, `Mission_Test`, 포탈의 선택 미션 출동 설정을 유지한다.

## 편집

Outliner의 `Blockout_Gwancheong` 아래에서 건물별 폴더를 선택한다. 벽·기둥·지붕·계단은 개별 StaticMeshActor이므로 직접 이동하거나 크기를 조정할 수 있다. 목업 전용 단색 머티리얼은 `/Game/Level/Blockout/Materials`에 있다.

`Scripts/ConfigureFireStationBlockout.py`는 에디터 Python 또는 PythonScript commandlet에서 초기 배치를 재생성한다. 실행 시 `Sobanggun.FireStation.Blockout.V1` 태그의 도형을 교체하므로, **도형을 수동 조정한 후 재실행하면 그 조정은 초기 배치로 돌아간다.** 사용자 추가 액터는 해당 태그가 없으면 보존된다. Python·EditorScriptingUtilities 플러그인은 실행 인자로만 활성화했으며 프로젝트 플러그인 설정은 바꾸지 않았다.

첫 실행 전 맵 사본은 `Saved/FireStationBlockout/Before/L_Prototype_FireStation.umap`, 배치 기록은 `Saved/FireStationBlockout/BuildAudit.json`에 있다.

## 제작 기준과 확인 범위

Epic의 [Blockout and Asset Production](https://www.youtube.com/watch?v=R5TsbnW4fk8) 흐름을 참고해 기본 도형 단계에서 건물 규모와 동선을 먼저 검토한다. 기존 설정을 가진 기능 액터를 유지하고, [EditorActorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/EditorActorSubsystem?application_version=5.8)으로 도형을 배치한 뒤 [LevelEditorSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LevelEditorSubsystem)으로 현재 레벨만 저장한다. 새로운 Runtime 코드나 모듈은 추가하지 않았다.

배치·저장 스크립트는 오류·경고 없이 완료했으며 목업 도형 121개를 생성했다. 기존 미션 ID·출동 설정·GameMode를 저장 직전에 확인했다. 지붕과 바닥 표식은 충돌을 끄고, 벽·기단은 카메라 채널을 무시하도록 두었다. 계단은 20cm 단차이며 현재 캐릭터의 최대 보행 단차는 45cm다. 캐릭터와 카메라의 기본값은 변경하지 않았다.

직접 플레이에서 마당 크기, 양옆 건물의 시야 가림, 게시판 접근과 출동을 확인한다. 사용자 검증용 플레이 창 하나에서 결과를 받아 후속 조정한다. C++ 변경이 없어 재빌드는 필요하지 않으며, 자동화 테스트 추가·쿠킹·패키징은 이번 범위에 포함하지 않는다.
