# 작은 관청 건물 모듈 키트 — SideWing v001

3m 한 칸을 기본으로 만든 첫 번째 작은 건물 키트다. 붉은 목구조, 밝은 회벽, 녹색 단청과 곡선 맞배지붕을 조합했다. 방 9×3m와 깊이 1.2m 툇마루를 구성하며, 16종 메시를 60개 부품으로 조립했다. 삼각형 수는 고유 모듈 합계 6,280개, 조립 건물 전체 17,996개다. 충돌 메시의 삼각형은 이 수에서 제외한다.

## Unreal에서 사용하기

콘텐츠 브라우저의 `Content/Assets/SobanggunBuildings/SideWingKit`을 연다.

- `Mesh`: 독립적으로 배치하는 정적 메시 16개. 이름은 `SM_Sobanggun_SW_...` 형식이다.
- `Material`: 메시마다 재질 인스턴스 1개, 총 16개.
- `Texture`: BaseColor·Roughness·Normal·Metallic 각 16개, 총 64개.
- `Blueprint/BP_Sobanggun_SideWing`: 기본 조립 건물. 레벨로 드래그해 배치한다.
- `Blueprint/BP_Sobanggun_SideWing_Cutaway`: 지붕·천장·앞벽·문을 숨긴 내부 확인용 조립 건물. 숨긴 14개 부품의 충돌도 껐다.

블루프린트의 Components에는 `Base`, `Structure`, `WallsFront`, `WallsRear`, `WallsSides`, `Doors`, `Roof` 그룹을 두었다. 기둥·보·벽·바닥·지붕을 선택해 교체하거나 이동할 수 있다. 방 내부는 통으로 비었고, 중앙 출입구에는 실제 개구부를 만들었다. 문틀과 양쪽 문짝도 별도 메시/컴포넌트다. 문짝 2개만 Movable이며 기본 각도는 약 85도 열린 상태다. 문 여닫기 상호작용이나 플레이어 접근에 따른 지붕 숨김 기능은 구현하지 않았다. Cutaway는 고정된 검토용 버전이다.

기존 FireStation 맵과 목업 액터는 변경하지 않았다. 이번 결과는 새 건물 키트와 조립 에셋이며, 거점의 기존 세 동을 교체 배치한 상태는 아니다. 중앙 본관·누문 제작도 이번 작은 건물 키트에 포함하지 않는다.

## 모듈 목록

| ID | 부품 | 삼각형 | 단순 충돌 헐 |
| --- | --- | ---: | ---: |
| SW_FoundationBay | 기단 한 칸 | 892 | 1 |
| SW_FloorBay | 실내 마루 한 칸 | 352 | 1 |
| SW_PorchBay | 툇마루 한 칸 | 352 | 1 |
| SW_StairFlight | 출입 계단 | 200 | 4 |
| SW_Column | 구조 기둥 | 196 | 1 |
| SW_BeamBay | 길이 방향 보 | 16 | 1 |
| SW_BeamDepth | 깊이 방향 보 | 16 | 1 |
| SW_WallSolid | 막힌 벽 | 188 | 1 |
| SW_WallWindow | 창 있는 벽 | 724 | 5 |
| SW_WallDoor | 출입구 있는 벽 | 264 | 3 |
| SW_DoorFrame | 문틀 | 172 | 3 |
| SW_DoorLeaf | 경첩식 문짝 | 596 | 1 |
| SW_CeilingBay | 실내 천장 한 칸 | 364 | 1 |
| SW_RoofBay | 맞배지붕 한 칸 | 1,308 | 6 |
| SW_GableEnd | 지붕 측면 마감 | 606 | 2 |
| SW_EaveBracket | 처마 받침 장식 | 34 | 0 |

## 규격과 연결 기준

- Blender 단위는 미터, Unreal 단위는 센티미터다. `(X,Y,Z)m → (100X,-100Y,100Z)cm`, `Unreal Yaw=-Blender Yaw`로 변환된다. 완성 건물의 정면은 Unreal +Y다.
- 한 칸은 X축 300cm다. 기둥 중심은 X=0,300,600,900cm이며, 벽 모듈의 양 끝은 기둥 폭만큼 비워 서로 맞물린다.
- `FoundationBay`, `FloorBay`, `PorchBay`, `CeilingBay`, `RoofBay`, `BeamBay`, 벽 3종은 3m 단위로 반복한다. 몸체를 늘릴 때 끝 박공을 이동하고, 반복 부품을 한 칸씩 추가한다.
- 기단 높이는 60cm, 마루 두께는 12cm, 실내 바닥면 높이는 72cm다. 출입 계단은 18cm 4단이다.
- 방의 천장 아래 유효 높이는 292cm다. 문틀 안쪽 개구부는 폭 140cm·높이 240cm이며, 하부 문턱을 두지 않았다. 열린 문짝을 포함한 실제 통과 폭은 더 좁아지므로 캐릭터 이동감은 플레이에서 확인한다.
- 벽/기둥의 하단은 바닥 위 72cm에 놓는다. 기둥 상단은 354cm, 주보 상단은 372cm다. 천장·지붕·박공은 Z=372cm를 기준으로 놓는다.
- `DoorFrame`은 개구부 중앙, `DoorLeaf`는 경첩 축이 피벗이다. 문짝 길이는 70cm다. 왼쪽 경첩 X=380cm, 오른쪽 경첩 X=520cm다.
- `GableEnd`는 건물 왼쪽 끝을 기준으로 제작했다. 오른쪽 끝은 180도 돌려 마감한다. 끝 처마는 약 45cm 돌출한다.
- `BeamDepth` 길이는 420cm이며, 90도 회전해 툇마루 앞부터 방 뒤까지 연결한다. 장식 `EaveBracket`에는 충돌이 없다.

정확한 60개 부품의 상대 위치/각도는 `Scripts/SobanggunSideWingAssembly.json`에 있다. 단면 버전에서 숨긴 부품도 Components에 남아 있어 개별적으로 다시 표시할 수 있다.

## 재질·충돌과 원본

각 모듈은 재질 슬롯 1개다. 기존 소품의 `/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps`를 부모로 재사용하므로 다른 프로젝트로 옮길 때는 Unreal의 Migrate로 의존성도 함께 가져간다. BaseColor만 sRGB이며, Roughness/Metallic은 선형 마스크, Normal은 DirectX 노멀맵 압축을 사용한다. 발광 강도는 0이다. 원본 UV0를 보존하고 라이트맵용 UV1을 생성했으며, 라이트맵 해상도는 128이다. Nanite·추가 LOD는 사용하지 않았다.

단순 UCX 충돌은 모듈별로 만들고 문/문틀의 개구부를 비웠다. 벽은 두께가 있는 메시이며 창호의 한지는 불투명 재질이다. 조립 부품은 캐릭터를 막고 Camera 채널은 무시한다. 엔진은 BlockAll에서 Camera 응답을 변경하면 프로필 이름을 Custom으로 저장한다. 단면의 숨긴 부품과 처마 장식은 NoCollision이다.

Blender 조립 원본 3개를 제공한다.

- `Sobanggun_SideWing_Assembled_v001.blend`: 전체 조립 상태.
- `Sobanggun_SideWing_Cutaway_v001.blend`: 앞벽/문/지붕을 숨긴 내부 확인 상태.
- `Sobanggun_SideWing_Exploded_v001.blend`: 부품 그룹을 띄운 분해도.

`assets/<모듈 ID>/`에는 편집 부재별 모델링 원본, 텍스처가 연결된 최종 `.blend`, FBX, 텍스처, 개별 렌더와 제작 보고서가 있다. 조립 장면의 1.8m 회색 인체 기준물·카메라·조명·스튜디오 바닥은 임포트하지 않았다. 아래 3개 PNG는 Blender 렌더이며 Unreal 플레이 화면은 아니다.

- `preview-assembled-exterior-v001.png`
- `preview-cutaway-interior-v001.png`
- `preview-exploded-assembly-v001.png`

## 임포트와 확인 기록

Unreal 5.8.3-58210709+++UE5+Release-5.8에서 98개 에셋을 저장한 뒤 새 명령줄 에디터 실행에서 재로드했다. 16종 모두 삼각형 수·충돌 헐 수·UV 2채널·재질/텍스처 연결과 색 공간 설정이 원본과 일치했다. 피벗을 포함한 경계와 축 변환도 확인했으며 최대 크기 오차는 0.00005375cm다. 조립 블루프린트 2개의 각 60개 메시 컴포넌트, 부모 그룹·이동/회전·가동성·표시·충돌 설정과 컴파일 정상 상태를 확인했다.

Blender에서 전체·내부·분해도 렌더를 검토했다. 이번 확인은 저장 에셋과 조립 데이터 확인이다. Unreal의 실제 GPU 화면, 플레이 이동감, 쿠킹/패키징은 확인하지 않았다.

- `Scripts/SobanggunSideWingManifest.json`: FBX 경로와 SHA-256, 16종 규격, 텍스처 역할.
- `Scripts/SobanggunSideWingAssembly.json`: 60개 부품 조립 규칙.
- `Scripts/ImportSobanggunSideWing.py`: 에디터/commandlet 임포트와 조립 블루프린트 생성.
- `Scripts/InspectSobanggunSideWing.py`: 저장 에셋과 블루프린트 재로드 검사.
- `Saved/SobanggunSideWingImport/ImportReport.json`, `Verification.json`: 실제 저장 및 검사 결과.

임포트 스크립트를 재실행하면 이 작업이 만든 메시·텍스처·재질을 원본으로 갱신한다. 기존 조립 블루프린트는 사용자 편집을 보존하기 위해 재생성하지 않는다. 다른 소유자의 에셋은 덮어쓰지 않는다. Python 플러그인은 명령줄 인자로만 켰고 프로젝트 설정을 바꾸지 않았다. Content/Assets는 기존 `.gitignore`에 따라 Git에서 제외되므로 이번 바이너리 에셋도 현재 미추적 상태다.

## 적용 근거

Epic의 [AssetImportTask](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AssetImportTask), [MaterialEditingLibrary](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary), [SubobjectDataSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/SubobjectDataSubsystem)를 참고하고 설치된 UE 5.8의 SubobjectDataInterface·FBX·재질 편집 소스와 기존 거점 에디터 스크립트를 확인했다. 메시마다 피벗과 단순 충돌을 유지하고, Actor 블루프린트의 SCS 컴포넌트로 조립해 에디터에서 부품을 직접 편집할 수 있게 했다. 런타임 C++과 기존 맵에는 변경을 추가하지 않았다.
