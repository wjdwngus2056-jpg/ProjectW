# FireStation 제작 모델 교체 배치 — 2026-12-07

> 후속 변경: 임시 평탄 지면을 제거하고 실제 Landscape와 연결 마당 배치를 적용했다. 아래 좌표·162개 배치는 최초 모델 교체 당시 이력이다. 현재 배치·137개 모델 액터·지형 기록은 [FireStationLandscape.md](FireStationLandscape.md)와 `Scripts/FireStationModelLayout.json`을 따른다.

## 적용한 레벨

`/Game/Level/L_Prototype_FireStation`에 제작한 본관·작은 동 2채·문루·담장·소품을 배치했다. 세 동과 중앙 마당, 문루에서 본관으로 이어지는 주 동선을 유지했으며 건물은 원래 모델 크기와 기둥 간격을 사용했다. 양옆 작은 동의 출입구는 마당을 향한다.

| 배치 | 액터 | 기준 위치/방향 |
| --- | --- | --- |
| 중앙 본관 | SG_MainHall | 기존 본관 중심 (1430,0)cm 유지, 정면 -X |
| 장비동 | SG_EquipmentWing | 기존 중심 (-180,-1280)cm 유지, 정면 +Y |
| 대원동 | SG_CrewWing | 기존 중심 (-180,1280)cm 유지, 정면 -Y |
| 입구 문루 | SG_GatePavilion | 기존 중심 (-1660,0)cm 유지, 정면 -X |

BP 피벗이 건물 중앙이 아니므로 위 표의 중심과 실제 액터 위치는 다르다. 정확한 액터 위치/회전/스케일은 `Scripts/FireStationModelLayout.json`에 기록했다. Outliner의 새 `Gwancheong` 폴더 아래에서 건물·담장·길·기능 표시를 구분할 수 있다.

담장은 수정된 CornerWall 4개와 StraightWall 반복으로 원래 대지 경계에 맞췄다. 일자 담장 길이만 소폭 조정하고 높이/두께는 원래 모델 치수를 보존했다. 문루 계단은 뒤쪽 우측에 있어 중앙 통과 동선을 비운다.

우물, 게시판, 깃발/깃대, 장비 거치대, 물통, 밧줄, 사다리도 제작 모델로 교체/배치했다. 북과 북 받침은 문루 BP의 기존 상층 조립을 사용한다. 소품의 새 상호작용은 추가하지 않았다.

## 기본도형 정리와 기능 보존

기존 목업의 `Sobanggun.FireStation.Blockout.V1`, `Sobanggun.FireStation.Courtyard.V3` 태그로 소유가 확인된 기본도형과 기존 템플릿 바닥을 정리했다. 새 액터를 모두 생성한 다음 이전 것을 지웠다. 삭제 286개, 신규 배치 162개이며 보존한 조명/기능 액터를 포함한 레벨의 영구 액터 수는 171개다.

- `BP_MissionPanel`: 기존 인스턴스와 `Mission_Test` ID, 200cm 상호작용 거리를 보존했다. 제작 게시판은 기존 위치 (850,-570,0)cm에 있다.
- `BP_Portal`: 기존 인스턴스와 선택 미션 출동 모드, 목적지 설정, 상호작용 거리를 보존했다. 문루 계단과의 간섭을 피하도록 (-1400,380,90)cm에서 (-1030,650,90)cm로 옮겼다. 두 깃발과 디딤돌 원으로 출동 위치를 표시했다.
- `PlayerStart`: 기존 (-150,0,94)cm 위치를 보존했다.
- World Settings의 `BP_WFireStationGameMode`와 기존 조명 액터 6개를 보존했다.
- 패널/포탈의 숨겨진 표시 메시와 상호작용용 쿼리 영역도 확인했다. 쿼리 영역의 추가 복구는 필요하지 않았다.

레벨에 보이는 `/Engine/BasicShapes` 메시와 기존 목업 태그는 0개다. 기능 BP 내부의 숨긴 표시 컴포넌트는 계층과 기능을 보존하기 위해 유지했다.

## 이번 바닥의 범위

Landscape 제작 전에 이동 지면이 사라지지 않도록 임시 평탄 흙바닥을 두었다. 기존 기본도형 길/수로는 작은 보조 메시를 제작해 교체했다.

- `Assets/SobanggunEnvironment/FireStationBase/Mesh/SM_Sobanggun_FS_GroundProxy`: 표면 Z=0의 100×100m 임시 흙바닥. 실제 Landscape가 아니다.
- `SM_Sobanggun_FS_PaverStone`: 마당과 기능 지점으로 이어지는 디딤돌. 원본은 70×100×6cm다.
- `SM_Sobanggun_FS_DrainSegment`: 기존 수로 방향을 따르는 1m 반복 석재 수로. 물은 정적 표현이다.

부품 3종은 기존 공통 재질을 상속하며, Blender 원본과 FBX/텍스처는 `D:/MyProject/artifacts/sobanggun-firestation-model-placement-20261207/v001/assets`에 있다. 새 지면의 표면을 Z=0으로 맞춰 건물 기단과 캐릭터 시작 높이를 그대로 사용할 수 있게 했다.

## 확인 결과와 백업

저장 전 배치 참조와 기능 설정을 확인하고, 저장 후 새 Unreal 프로세스에서 레벨을 다시 열어 확인했다. 162개 배치 액터의 위치/회전/크기·메시, 본관 110개/양옆 각 60개/문루 63개의 BP 메시 컴포넌트, 출입구 방향과 기능 쿼리를 검사했다. 실제 레벨 조명을 사용하는 개요·입구·마당 시점도 촬영했다.

- 백업: `Saved/FireStationModelPlacement/BeforeModelPlacement/L_Prototype_FireStation.umap`
- 배치 기록: `Saved/FireStationModelPlacement/PlacementReport.json`
- 재로드 검사: `Saved/FireStationModelPlacement/Verification.json`
- 스크립트: `Scripts/PlaceFireStationModels.py`, `Scripts/InspectFireStationModels.py`
- 배치/렌더 원본: `D:/MyProject/artifacts/sobanggun-firestation-model-placement-20261207/v001`

교체한 레벨을 사용하는 플레이 창 하나를 열고 캐릭터와 게임 HUD가 표시되는 것까지 확인했다. 자동 캐릭터 이동·미션 왕복·쿠킹/패키징 검증은 실행하지 않았다. 수동 플레이에서는 문루 통과, 각 동의 계단과 문, 게시판 선택·출동 위치를 확인한다. 건물 내부에 진입했을 때의 지붕 가림 처리도 후속 카메라 작업 항목이다.

이후 모델 배치는 새 `PlaceFireStationModels.py`를 기준으로 관리한다. 이 스크립트의 소유 태그를 가진 배치만 재생성하며, 이후 사용자가 수동 추가한 별도 액터는 보존한다. 이전 기본도형 생성 스크립트는 제작 이력이다.

## 다음 작업: 지면과 주변 환경 구성안

권장안은 **건물과 길은 수동 설계, 외곽 지형은 Landscape, 수목/풀의 반복은 제한된 PCG**로 나누는 방식이다. 이번 턴에는 실제 Landscape 조형과 환경 식생 생성까지 구현하지 않았다.

1. 현재 건물/문루/게시판/출동 위치를 기준으로 걷는 동선을 먼저 확정한다. 중앙 마당, 문루 세 통로, 계단 앞, 게시판 앞과 출동 원 안은 배치 금지 구역으로 둔다.
2. 임시 지면을 작은 Landscape로 교체한다. 첫 후보는 127×127 정점, 63 quad 섹션 2×2, 1개 컴포넌트, XY 스케일 100cm로 약 126×126m다. 관청 안은 Z=0으로 평탄하게 두고 담장 밖에서만 완만한 경사를 만든다. 건물/길을 지형 높이에 자동 투영하지 않아 기단·계단 접합을 유지한다.
3. Landscape 재질은 `다져진 흙`, `자갈`, `잔디`, `젖은 흙` 4층으로 시작한다. 마당 중앙은 흙, 디딤돌 주변은 자갈, 담장 밑/외곽은 드문 풀, 수로 주변은 젖은 흙으로 구분한다. 가까운 돌길·문턱·수로는 현재의 별도 메시를 유지한다.
4. 담장 밖에 낮은 지형 둔덕과 숲을 두고, 입구에서 바깥으로 이어지는 흙길을 만든다. 뒤쪽 숲과 바위가 배경의 깊이를 만들게 한다. 본관 옆의 기존 확장 여백은 시설 후보 공간으로 비워 둔다.
5. 주요 나무 1~2그루와 큰 바위는 카메라 시야를 보며 직접 배치한다. 반복되는 작은 나무·덤불·풀만 PCG로 흩뿌린다. 건물·담장·길 주변의 제외 영역, 경사 제한, 고정 seed를 적용하고 거점용 생성은 에디터에서 확정하는 방식을 우선한다.

환경 자산의 다음 제작 순서는 `소나무/잡목 → 낮은 바위 → 풀뭉치/덤불 → 담장 밑 경계석·수로 끝 마감`을 제안한다. 마당에 오브젝트를 채우기보다 외곽에 밀도를 두고 캐릭터와 상호작용 지점을 읽기 쉽게 유지한다.

위 Landscape 크기는 Epic의 [Landscape Technical Guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-technical-guide-in-unreal-engine)의 권장 조합과 그리드 계산을 기준으로 한 시작안이다. PCG는 [Epic PCG Framework 안내](https://dev.epicgames.com/documentation/unreal-engine/procedural-content-generation-framework-in-unreal-engine)의 반복 배치 도구로 제한해 사용한다. 현재 설치된 엔진은 UE 5.8.3이며, 상세 PCG 노드/플러그인 구성은 해당 구현 단계에서 로컬 API와 다시 대조한다.
