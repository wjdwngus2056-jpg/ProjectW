# 관청 모델 개선본 적용 — 2026-12-07

사용자가 승인한 검토본 57종을 기존 Unreal 경로에 재임포트했다. 소품/담장 17종, 부속동 16종, 본관/문루 24종이다. `/Game/Assets/SobanggunGwancheong`, `/Game/Assets/SobanggunBuildings/SideWingKit`, `/Game/Assets/SobanggunBuildings/MainHallGateKit`의 기존 Static Mesh, 재질 인스턴스와 텍스처를 갱신했다. 공유 부모 재질 `M_SobanggunProps`와 에셋 경로는 유지했다.

`L_Prototype_FireStation`에서 사용하는 대상 메시 컴포넌트 355개, 고유 메시 54종의 참조를 갱신하고 맵을 저장했다. 업데이트 전후에 171개 액터의 위치·회전·크기·태그, 메시/재질 경로, 충돌 프로필·가시성 상태를 비교해 일치함을 확인했다. 미션 패널, 선택 미션 출동 포탈, PlayerStart, GameMode 및 기존 건물 방향/배치도 유지했다. 지형·식생·담장 배치 변경은 컨셉 검토 이후의 별도 작업이다.

## 원본과 작업 파일

- 승인 제작본: `D:/MyProject/artifacts/sobanggun-model-quality-pass-20261207/v001`.
- 재임포트 전 콘텐츠와 목록 백업: `D:/MyProject/artifacts/sobanggun-quality-reimport-20261207/v001/before`.
- `Scripts/SobanggunPropsManifest.json`, `SobanggunSideWingManifest.json`, `SobanggunGovernmentManifest.json`은 새 FBX/텍스처/삼각형 수/치수/SHA-256을 가리킨다.
- `Scripts/ReimportSobanggunQualityPass.py`는 기존 소유 에셋만 같은 경로에 갱신하며 자동 FBX 재질 생성과 자동 충돌 생성을 사용하지 않는다. 기존 UCX를 보존하고 원본 노멀을 가져오며 라이트맵 UV를 생성한다.
- `Scripts/InspectSobanggunQualityPass.py`는 저장본과 레벨을 새 프로세스에서 읽어 확인한다.

## 확인

UE 5.8.3의 별도 실행에서 메시 57종의 실제 삼각형 수와 충돌 수, 재질 슬롯, 생성된 라이트맵 UV, 원본 SHA를 확인했다. 재질 부모/할당, BaseColor의 sRGB, Roughness/Metallic의 선형 마스크, DirectX 노멀 압축과 녹색 채널 설정, 재질 파라미터 연결도 확인했다. 기존 `InspectFireStationModels.py`의 배치/기능 액터 검사도 통과했다.

결과는 `Saved/SobanggunQualityReimport/ImportReport.json`, `Verification.json`과 위 아티팩트 폴더에 있다. 같은 폴더의 SceneCapture 이미지는 저장된 레벨의 메시 확인용이다. 단일 오프스크린 프레임의 노출·간접광은 실제 플레이와 차이가 있으므로 조명 완성본으로 사용하지 않는다. 캡처용 액터는 삭제했고 캡처 월드는 다시 저장하지 않았다. 자동 플레이 입력, 쿠킹·패키징, C++ 변경은 수행하지 않았다.

`Content/Assets/*`의 기존 Git ignore 규칙은 유지했다. 이번 작업 밖의 변경은 그대로 두었다.

## 구현 근거

[Epic의 재임포트 설명](https://dev.epicgames.com/documentation/en-us/unreal-engine/reimporting-assets-automatically-in-unreal-engine)과 기존 프로젝트의 `AssetImportTask`/명시적 `FbxFactory` 경로를 따랐다. 실행 중에만 Interchange 플래그를 바꿨다가 복원했다. 설치된 5.8 재질 설정 함수의 반환값 대신 실제 파라미터를 다시 읽어 적용을 확인하는 기존 방법을 유지했다.
