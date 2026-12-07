# 관청 중앙 본관·입구 문루 모듈 키트 — 2026-12-07

기존 작은 동에 이어 중앙 본관과 입구 문루를 제작하고 Unreal에 임포트했다. 초기 개별 콘셉트의 붉은 목재·녹색 단청·밝은 회벽·회색 기와를 이어가며, 본관에는 높은 기단과 큰 팔작지붕, 문루에는 통과 가능한 하층과 계단으로 연결되는 상층을 만들었다. 조선풍 창작 판타지의 1차 게임용 모듈 제작본이다.

## Unreal에서 배치하기

콘텐츠 브라우저에서 `Content/Assets/SobanggunBuildings/MainHallGateKit/Blueprint`를 연다.

| 블루프린트 | 용도 | 메시 컴포넌트 |
| --- | --- | ---: |
| BP_Sobanggun_MainHall | 본관 전체 조립 | 110 |
| BP_Sobanggun_MainHall_Cutaway | 본관 지붕·천장·앞벽·문을 숨긴 내부 검토용 | 110 |
| BP_Sobanggun_GatePavilion | 입구 문루 전체 조립 | 63 |
| BP_Sobanggun_GatePavilion_Cutaway | 문루 지붕·대문을 숨긴 구조 검토용 | 63 |

기존 FireStation 맵과 목업 액터는 그대로 두었다. 위 일반 버전 BP를 레벨에 드래그하면 새 건물을 배치할 수 있다. 기존 세 동을 자동 교체하거나 거점 맵을 저장한 작업은 아니다. 좌우 작은 동은 이전 `SideWingKit`의 조립 건물을 재사용한다.

신규 에셋은 Mesh 24개, Material Instance 24개, Texture 96개, Blueprint 4개로 총 148개다. 각 모듈은 독립 메시이며 본관/문루의 Components에서 부품 단위로 이동·교체할 수 있다. `Base`, `Structure`, `WallsFront`, `WallsRear`, `WallsSides`, `Doors`, `Roof`, `Railings`, `Stairs`, `Fixtures` 중 건물에 필요한 그룹을 사용한다.

## 본관 규격

- 3m 간격 5칸, 실내 15×6m, 정면 툇마루 깊이 1.2m.
- 기단 1.08m와 마루 0.12m를 합쳐 실내 바닥은 지상 1.2m다. 정면 계단은 폭 3m, 단높이 20cm의 6단이다.
- 기둥은 마루 위에서 3.9m 높이이며, 보 상단/지붕 기준은 지상 5.4m다. 장식 상단을 포함한 최대 높이는 약 8.56m로 작은 동보다 크고 높다.
- 중앙 문틀의 유효 폭은 2m, 높이는 2.7m다. 문짝 2개를 분리하고 약 85도 열린 상태로 조립했다. 마루는 출입구를 가로질러 이어지고 문턱은 없다.
- 벽은 안팎을 모두 표현하며 창호의 한지는 불투명이다. 내부는 가구/칸막이를 추가할 수 있는 하나의 열린 방이다.
- 지붕은 3m 중앙 칸 3개와 양끝 팔작 마감 2개로 분리했다. 끝 부품은 180도 회전해서 반대편에 놓으며 음수 스케일로 반사하지 않는다.
- 전체 조립 기준 삼각형 수는 42,124개다. 재사용한 마루·천장·현판·등롱까지 포함하며 충돌 헐은 제외한다.

## 문루 규격과 통행

- 3m 간격 3칸, 상층 마루 9×3m. 하층 포석의 보행면은 약 18cm, 상층 마루는 지상 3.3m다.
- 하층 석주 8개와 상층 목주 8개를 분리했다. 하층에는 3개 통로가 있고 각 대문틀의 유효 폭은 2.3m, 높이는 2.5m다.
- 철물/황동 장식을 포함한 목재 대문짝은 경첩 피벗으로 분리했다. 대문짝 6개는 약 88도 열린 상태다.
- 상층 높이는 기둥 2.4m+보 0.3m이며 지붕 기준은 지상 6m다. 지붕 장식까지 최대 높이는 약 7.86m다.
- 후면 우측에 상층 계단을 놓았다. 중앙 통로 뒤는 비우고 우측 난간의 출입구로 연결했다. 계단은 유효 폭 1.2m, 단높이 약 18.3cm의 18단이며 수평 길이는 5.04m다. 계단과 손잡이 충돌을 포함했다.
- 배치할 때 후면으로 약 6.6m까지 뻗는 계단 공간을 확보한다. 계단 위쪽의 난간 통로는 폭 1.36m다.
- 기존 북과 북 받침을 상층 왼쪽 칸에 조립했다. 실제 북 상호작용은 포함하지 않는다.
- 전체 조립 삼각형 수는 29,176개다. 북과 받침을 포함하며 충돌 헐은 제외한다.

열린 문짝은 해당 문틀의 유효 폭 일부를 차지한다. 실제 캐릭터 이동감과 카메라 가림 처리는 플레이에서 확인/조정할 사항이다. 이번에는 개구부·계단·난간의 기하와 저장 충돌을 검사했으며 플레이 테스트를 실행하지 않았다. 자동 문 여닫기나 플레이어 접근에 따른 지붕 숨김도 구현하지 않았다. Cutaway는 고정된 검토용 버전이며 숨긴 부품은 표시와 충돌을 함께 껐다.

## 새 모듈 24종

| ID | 부품 | 삼각형 | 충돌 헐 |
| --- | --- | ---: | ---: |
| GV_BeamBay | 공용 3m 단청 보 | 16 | 1 |
| MH_FoundationBay | 본관 높은 기단 한 칸 | 1,772 | 1 |
| MH_StairFlight | 본관 정면 6단 계단 | 352 | 6 |
| MH_Column | 본관 장주 | 192 | 1 |
| MH_BeamDepth | 본관 깊이 방향 보 | 16 | 1 |
| MH_WallSolid | 본관 회벽 | 368 | 1 |
| MH_WallWindow | 본관 창호벽 | 968 | 5 |
| MH_WallDoor | 본관 출입구벽 | 180 | 3 |
| MH_DoorFrame | 본관 문틀 | 132 | 3 |
| MH_DoorLeaf | 본관 분리 문짝 | 636 | 1 |
| MH_RoofBay | 본관 팔작지붕 중앙 칸 | 1,308 | 6 |
| MH_RoofEnd | 본관 팔작지붕 끝 | 2,056 | 30 |
| MH_Bracket | 공용 삼단 공포 | 66 | 0 |
| GT_PavingBay | 문루 하부 포석 | 1,068 | 1 |
| GT_StonePier | 문루 하층 석주 | 364 | 1 |
| GT_DeckBay | 문루 상층 마루틀 | 492 | 1 |
| GT_UpperColumn | 문루 상층 기둥 | 192 | 1 |
| GT_RailingBay | 문루 3m 난간 | 484 | 1 |
| GT_RailingLanding | 문루 계단 출입 난간 | 616 | 2 |
| GT_StairFlight | 문루 후면 상층 계단 | 1,672 | 20 |
| GT_DoorFrame | 문루 대문틀 | 132 | 3 |
| GT_DoorLeaf | 문루 철물 대문짝 | 840 | 1 |
| GT_RoofBay | 문루 팔작지붕 중앙 칸 | 1,308 | 6 |
| GT_RoofEnd | 문루 팔작지붕 끝 | 2,056 | 30 |

고유 신규 메시의 삼각형 합은 17,286개다. `GV_BeamBay`와 `MH_Bracket`은 두 건물에서 공통으로 사용한다. 기존 `SW_FloorBay`, `SW_PorchBay`, `SW_CeilingBay`, `BlankPlaque`, `EaveLantern`, `Drum`, `DrumStand` 7종은 복제 임포트하지 않고 기존 에셋을 참조한다.

## 재질·축·피벗

각 새 모듈은 재질 슬롯 1개, 원본 UV0+라이트맵 UV1의 2채널이다. 라이트맵 해상도 128, Nanite/추가 LOD 없음으로 이전 키트와 맞췄다. BaseColor는 sRGB, Roughness/Metallic은 선형 마스크, Normal은 DirectX 형식의 Normalmap 압축이다. 신규 재질 인스턴스의 발광 강도는 0이며 기존 등롱의 재질만 원래 발광 설정을 따른다. 등롱에 별도 라이트 액터는 추가하지 않았다.

부모 재질은 기존 `/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps`를 재사용한다. 이 폴더와 `SideWingKit`의 7종 재사용 모델을 삭제하면 참조가 끊어진다. 다른 프로젝트로 옮길 때는 Unreal의 Migrate로 의존 에셋을 함께 가져간다.

Blender 미터 좌표 `(X,Y,Z)`는 Unreal 센티미터 `(100X,-100Y,100Z)`가 되며 Unreal Yaw는 Blender Yaw의 반대 부호다. 정면은 Blender -Y, Unreal +Y다. 각 조립 액터의 원점은 왼쪽 앞 기둥 계열의 X=0 기준 지면이며 중앙 피벗은 아니다. 부품별 정확한 위치/각도는 `Scripts/SobanggunGovernmentAssemblies.json`을 따른다.

- 보·벽·지붕 중앙 칸은 X축 3m 반복이다. 기둥 하단, 문틀 중앙, 문짝 경첩, 계단 뒤쪽 상단 접합점이 각 부품의 기준이다.
- 본관 벽 하단은 Z=120cm, 문루 석주는 Z=18cm, 상층 목주와 난간은 Z=330cm다.
- 지붕/천장은 벽과 분리되어 있으며, `Roof` 그룹을 숨기거나 교체할 수 있다.
- 삼단 공포는 장식 전용으로 충돌을 껐다. 통행/지지 부재는 단순 UCX 충돌을 사용하며 Camera 채널은 무시한다.

## Blender 원본과 미리보기

`Sobanggun_MainHall_Assembled_v001.blend`, `Sobanggun_GatePavilion_Assembled_v001.blend`가 전체 조립 원본이다. 각 건물에 `_Cutaway_`, `_Exploded_` 버전도 있다. 6개 조립 파일은 텍스처를 패킹했다.

`assets/<ID>/`에는 부재별 편집 원본 `*_ModelingSource_v001.blend`, 텍스처 연결된 최종 `.blend`, FBX, 텍스처 5장(BaseColor/Roughness/Metallic/Normal_GL/Normal_DX), 개별 렌더와 제작 보고서를 넣었다. FBX에는 DirectX 노멀과 UCX가 포함된다. 조립 장면의 스튜디오 바닥·조명·카메라·인체 크기 표식은 Unreal 임포트 대상이 아니다.

- `MainHall-preview-...png`, `GatePavilion-preview-...png`: Blender 외관·단면·분해도 렌더.
- `Unreal-MainHall-front/rear-v001.png`, `Unreal-GatePavilion-front/rear-v001.png`: Unreal D3D12의 임시 월드에서 촬영한 실제 조립 에셋. 검토 조명이므로 플레이 맵의 조명과 다르다.
- `Sobanggun_MainHall_Gate_ModularKit_v001.zip`: 신규 모델의 Blender/FBX/텍스처, 조립 원본, 참고 이미지와 제작 스크립트 묶음. Unreal 바이너리 에셋은 프로젝트의 Content 폴더에 저장되어 있다.

## 확인 결과와 재실행

원본 부재의 면 방향을 베이크 전에 검사하고, 삼각 분할을 확정한 뒤 텍스처를 구웠다. 24개 FBX를 Blender에 다시 읽어 닫힌 부재 505개가 모두 바깥을 향하는지 확인했다. 양면 재질로 뒤집힌 면을 가리지 않았다.

새 Unreal 프로세스에서 저장된 148개 에셋을 재로드했다. 24개 메시의 삼각형·치수·원점/축·충돌 헐·UV와 재질/텍스처 연결이 원본과 일치했고 최대 크기 오차는 0.00007248cm다. 4개 조립 BP의 컴파일 상태, 110/63개 부품의 부모 그룹·위치·회전·가동성·표시·충돌도 검사했다. 일반 버전을 실제로 스폰해 같은 컴포넌트 수를 확인하고 앞뒤 렌더를 검토했다. 임시 월드는 저장하지 않았으며 쿠킹/패키징은 수행하지 않았다.

- `Scripts/ImportSobanggunGovernment.py`: 새 24종만 임포트하고 조립 BP를 생성한다.
- `Scripts/InspectSobanggunGovernment.py`: 저장 에셋과 조립 속성을 다시 검사한다.
- `Scripts/SobanggunGovernmentManifest.json`: FBX SHA-256·규격·텍스처·기존 메시 참조 목록.
- `Scripts/SobanggunGovernmentAssemblies.json`: 두 건물의 조립 명세.
- `Saved/SobanggunGovernmentImport/ImportReport.json`, `Verification.json`: Unreal 저장/검사 결과.
- 작업 폴더의 `geometry-verification-v001.json`, `unreal-render-review.json`: FBX 면 방향/실제 스폰·렌더 확인 기록.

재실행은 이 작업이 만든 메시/텍스처/재질을 원본으로 갱신하되 이미 있는 조립 BP는 사용자 편집을 보존하기 위해 재생성하지 않는다. 다른 소유자의 에셋은 덮어쓰지 않는다. 모델이나 명세를 옮겨 재사용할 때 매니페스트의 절대 원본 경로를 새 위치에 맞춘다. Python 플러그인은 실행 인자로만 켰으며 프로젝트의 플러그인 설정은 바꾸지 않았다.

기존 `.gitignore`의 `Content/Assets/*` 규칙에 따라 새 바이너리 에셋도 현재 Git 추적에서 제외된다. 요청한 Assets 위치를 유지했고 ignore 규칙은 수정하지 않았다.

## 적용 근거

설치된 UE 5.8.3의 `SubobjectDataInterface/Private/SubobjectDataSubsystem.cpp`와 `UnrealEd/Private/Fbx/FbxStaticMeshImport.cpp`, 이전 소품/작은 동의 임포트 절차를 확인했다. SCS의 SceneComponent/StaticMeshComponent로 조립해 에디터에서 부품을 직접 편집하고 기존 단순 충돌과 피벗을 보존했다. 새로운 런타임 C++·PCG 시스템이나 게임플레이 동작은 추가하지 않았다.
