# 관청 모델 임포트

2026-12-06, UE 5.8.3 기준으로 지금까지 Blender에서 완성한 17종만 임포트했다. 콘텐츠 브라우저에서 `/Game/Assets/SobanggunGwancheong`을 연다.

| 하위 폴더 | 내용 |
| --- | --- |
| `Mesh` | Static Mesh 17개, `SM_Sobanggun_<ID>` |
| `Material` | 공통 PBR 재질 `M_SobanggunProps` 1개와 모델별 `MI_Sobanggun_<ID>` 17개 |
| `Texture` | BaseColor·Roughness·Normal·Metallic·Emissive 중 원본에 있는 텍스처 67개 |

총 102개 에셋이며, 렌더 메시 삼각형의 합은 18,130개다. 건물 컨셉 이미지와 Blender 촬영용 바닥·조명·카메라는 임포트 대상에 포함하지 않았다. 기존 거점 목업, 기능 액터, 맵과 프로젝트 플러그인 설정은 수정하지 않았다.

## 모델 목록

| ID | 모델 | 삼각형 | UCX 충돌 |
| --- | --- | ---: | ---: |
| NoticeBoard | 게시판 | 2,608 | 6 |
| StraightWall | 일자 담장 | 1,396 | 2 |
| BannerCloth | 깃발 천 | 680 | 0 |
| BannerPole | 깃대 | 560 | 3 |
| CornerWall | 코너 담장 | 1,624 | 4 |
| RedColumn | 붉은 기둥 | 364 | 1 |
| GongpoBracket | 공포 부재 | 688 | 1 |
| RoofCorner | 처마 코너 | 1,008 | 1 |
| StoneWell | 돌 우물 | 1,628 | 15 |
| Drum | 북 | 1,872 | 1 |
| DrumStand | 북 받침 | 956 | 7 |
| WoodenLadder | 사다리 | 424 | 12 |
| EquipmentRack | 장비 거치대 | 800 | 11 |
| WoodenBucket | 물통 | 858 | 17 |
| RopeCoil | 밧줄 묶음 | 1,792 | 1 |
| EaveLantern | 등롱 | 584 | 3 |
| BlankPlaque | 빈 현판 | 288 | 1 |

모두 정적 메시다. 깃발의 바람, 우물의 물 시뮬레이션, 소품의 상호작용이나 등롱의 별도 조명 액터는 이번 임포트 범위에 포함하지 않는다.

## 배치와 조립 좌표

FBX의 미터 크기를 Unreal의 센티미터로 변환했다. 이 임포트 설정에서는 Blender `(X, Y, Z)m`가 Unreal `(100X, -100Y, 100Z)cm`에 대응한다. 원본 설명의 `-Y 정면`은 임포트 후 `+Y 정면`이 된다. 메시 피벗은 원본의 바닥·북 중심·고정부 기준을 유지한다.

- 일자 담장은 X축 길이 300cm다. 원점을 한쪽 끝에 두고 X축으로 300cm씩 복제한다.
- 코너 담장 원점을 배치한 뒤, 일자 담장 하나를 `(150, 0, 0)`cm에 놓는다. 다른 일자 담장은 `(0, -150, 0)`cm에 두고 Yaw를 -90도로 돌리면 두 팔에 연결된다.
- 깃대를 원점에 놓고 깃발 천을 `(0, 3.5, 245)`cm에 놓으면 가로봉과 소매가 맞는다.
- 북 받침을 원점에 두고 북을 `(0, 0, 150)`cm에 놓는다.
- 등롱과 현판은 벽 부착면 중심이 원점이며, 몸체가 +Y 방향으로 돌출한다.
- 기둥 높이는 300cm, 사다리 높이는 320cm다. 전체 치수와 경계는 검증 JSON에 기록했다.

## 재질과 메시 설정

각 메시의 재질 슬롯은 1개다. 공통 재질을 상속한 모델별 인스턴스에서 `BaseColorTexture`, `RoughnessTexture`, `NormalTexture`, `MetallicTexture`, `EmissiveTexture`를 변경할 수 있다.

- BaseColor·Emissive는 sRGB, Roughness·Metallic은 선형 마스크로 읽는다.
- 노멀은 제공된 `Normal_DX` 파일을 사용하고 Normalmap 압축을 적용했다. 녹색 채널은 추가 반전하지 않는다.
- 금속 마스크가 없는 게시판·일자 담장은 `UseMetallicMask=0`이다. 마스크가 있는 나머지 모델은 1이다.
- 등롱만 `EmissiveStrength=1`이며, 나머지는 0이다. 별도의 포인트 라이트를 생성하지 않았다.
- 원본 UV는 채널 0으로 유지하고, 라이트맵용 UV 채널 1을 생성했다. 라이트맵 해상도는 128이다.
- 원본 노멀을 가져오고 엔진에서 접선을 생성한다. Nanite와 자동 LOD 추가는 사용하지 않았다.
- 원본의 UCX 충돌을 보존했고, 자동 충돌 생성은 껐다. 깃발 천에는 충돌이 없다.

## 작업 스크립트와 확인 결과

- `Scripts/SobanggunPropsManifest.json`: 임포트 대상을 17종으로 고정한 목록. FBX SHA-256, 원본 경로, 텍스처 역할, 치수와 충돌 수를 포함한다.
- `Scripts/ImportSobanggunProps.py`: 전용 폴더에 임포트하고 공통 재질/인스턴스를 연결한다. 이 작업의 소유 메타데이터가 없는 기존 에셋은 덮어쓰지 않는다. 재실행하면 이 작업이 만든 모델과 재질은 원본 기준으로 갱신된다.
- `Scripts/InspectSobanggunProps.py`: 저장된 에셋을 읽어 메시 수, 삼각형 수, 크기, 충돌, UV, 재질 상속/할당, 텍스처와 색 공간 설정을 확인한다.

PythonScriptPlugin과 EditorScriptingUtilities는 실행 인자로만 켰다. UCX와 명시한 이름/피벗을 제어하기 위해 해당 실행 동안 FbxFactory 경로를 사용하고, Interchange의 프로세스 설정은 종료 전에 복원했다. 설치된 5.8의 재질 인스턴스 설정 함수에는 설정 뒤에도 false를 반환하는 구현이 있어, 스크립트에서는 실제 파라미터 값을 읽어 적용 결과를 검증한다. 무창 commandlet에서 생성되지 않는 StaticMeshEditorSubsystem 대신 메시/BodySetup의 저장 속성을 직접 확인한다.

새 Unreal 실행에서 102개 저장 에셋을 다시 읽어 검증을 완료했다. 17개 모두 삼각형 수와 충돌 수가 원본과 일치하고, 최대 크기 오차는 약 0.000025cm다. 메시마다 재질 슬롯 1개, UV 채널 2개를 확인했다. 이번 검증은 에셋 데이터 확인이며 실제 플레이·GPU 화면 검토·쿠킹·패키징은 수행하지 않았다.

결과는 `Saved/SobanggunPropsImport/ImportReport.json`과 `Saved/SobanggunPropsImport/Verification.json`에 있다. 별도 작업 기록과 로그는 `D:/MyProject/artifacts/sobanggun-unreal-import-20261206`에 보존한다.

기존 `.gitignore`의 `Content/Assets/*` 규칙에 따라 임포트한 바이너리 에셋은 현재 Git 추적 대상에서 제외된다. 이번 요청의 폴더 위치를 따랐으며 ignore 규칙은 바꾸지 않았다.

## 적용 근거

Epic의 [AssetImportTask 문서](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/AssetImportTask)와 [MaterialEditingLibrary 문서](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary)를 참고하고, 설치된 UE 5.8.3 API/엔진 소스에서 실제 속성과 동작을 확인했다. 기존 `Scripts/ConfigureFireStationBlockout.py`와 같은 에디터 Python/commandlet 작업 경로를 사용해 런타임 코드나 기존 맵을 변경하지 않고 콘텐츠만 추가했다.

## CornerWall 면 방향 수정 — 2026-12-06

사용자 화면에서 코너 담장의 한쪽 벽과 기와가 검게 보이고 일부 삼각형이 빠지는 문제가 확인됐다. 코너 제작의 XY 좌표 반사 후 일부 닫힌 부재의 정점 순서가 안쪽을 향했다. 최초 Blender 미리보기는 뒷면도 표시하므로 이 결함을 충분히 드러내지 못했다.

수정 제작본은 `D:/MyProject/artifacts/sobanggun-cornerwall-fix-20261206/v002/assets/CornerWall`에 있다. 좌표 반사 뒤 노멀 캐시를 갱신하고, 닫힌 부재의 부호 체적이 양수가 되도록 면 방향을 보정했다. 베이크 전에 삼각 분할을 고정하고 BaseColor/Roughness/Normal/Metallic을 다시 구웠다. 최종 Blender 파일과 FBX 왕복 검사에서 닫힌 부재 70개 모두 양의 체적을 확인했다. 열린 단청 도색 면 4개는 지정된 바깥 방향을 유지했다.

`Scripts/SobanggunPropsManifest.json`의 CornerWall 항목만 v002 FBX/텍스처 및 새 SHA-256으로 갱신했다. `Scripts/ReimportSobanggunCornerWall.py`로 기존 `SM_Sobanggun_CornerWall`, 재질 인스턴스 1개, 텍스처 4개를 같은 경로에 재임포트했다. 공통 부모 재질을 양면으로 바꾸지 않았다. 1,624 tris, 4개 충돌 헐, 기존 치수와 피벗/담장 연결점도 유지했다. 나머지 소품과 기존 맵은 변경하지 않았다.

새 제작 스크립트와 면 방향 검사 결과, 수정 전 Unreal 에셋 백업은 `D:/MyProject/artifacts/sobanggun-cornerwall-fix-20261206`에 보존한다. 재임포트 결과는 `Saved/SobanggunCornerWallReimport/ImportReport.json`에 기록한다. 원본 v001은 제작 이력으로 남긴다.

수정 후 새 Unreal 실행에서 저장된 에셋 102개를 읽는 기존 검사를 통과했다. 별도 임시 월드에서 D3D12 SceneCapture로 담장 안쪽·바깥쪽을 촬영해 벽과 기와의 면 누락이 사라진 것을 확인했다. 검토 이미지 `unreal-fixed-interior.png`, `unreal-fixed-exterior.png`는 위 수정 작업 폴더에 있다. 캡처 전에 `Editor.AsyncAssetCompilationFinishAll`로 셰이더와 텍스처 컴파일을 마쳤다. 검토용 월드는 저장하지 않았고 실제 플레이/기존 레벨 편집은 수행하지 않았다. 이미 열려 있던 에디터가 이전 메시를 보관 중이면 해당 에셋의 Reload로 디스크의 수정본을 불러온다.
