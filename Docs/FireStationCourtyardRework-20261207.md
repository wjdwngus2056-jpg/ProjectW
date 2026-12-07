# FireStation 담장·마당 재배치 — 2026-12-07

체크포인트 `6bbeffa`와 태그 `checkpoint/firestation-before-courtyard-20261207`를 만든 뒤 `feature/firestation-courtyard-rework`에서 진행했다. LFS는 사용하지 않았다. 이 문서 이후의 레벨 수정은 작업 트리에 남긴다.

## 변경

- 문루·본관의 진입 축을 정리하고 두 부속동을 안쪽으로 옮겨 정면과 툇마루가 보이게 회전했다. 기존 건물 Blueprint 액터 네 개의 정체성과 조립 부재는 유지한다.
- 외곽 담장을 높이에 따라 계단식으로 연결했다. 단순 사각형보다 굴곡 있는 외곽을 사용하며 문루 진입부와 남측 3m 작업 출입구를 남긴다. 작은 작업 출입구는 기존 기둥·보·지붕을 재사용한다.
- 본관 전면 계단을 두 구간과 중간참으로 나누고 참 양옆에도 돌 마감을 넣었다. 작업·생활·본관 마당은 각각 1.2m·2.4m·3.6m 높이다.
- 실제 Landscape의 높이 데이터를 갱신했다. 기존 Floor 메시를 되살리거나 지형 프록시로 대체하지 않는다. 주변 언덕, 진입로 및 외곽 작업 통로를 지형에 반영했다.
- 흙·자갈길·젖은 흙·비탈의 암반 표면을 나누고 지붕과 돌의 명도를 낮췄다. 자연석은 외곽과 향후 식재 공간에 모아 배치했다. 식생 에셋은 후속 작업이다.

## 파일과 재현

- `Scripts/GenerateFireStationCourtyard.py`: 원본 배치와 지형·표면 자료 생성. 자료 경로는 `D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001`이다. `before`의 원본 레벨/배치와 최초 전후 비교 화면은 덮어쓰지 않는다.
- `Scripts/ApplyFireStationCourtyard.py`: 공식 Editor API로 지형·배치·액터 재질을 적용한다.
- `Scripts/ReviewFireStationCourtyard.py`: 별도로 실행한 오프스크린 에디터에서 실제 뷰포트를 촬영하고 저장본을 확인한 뒤 해당 에디터를 종료한다. 사용자 편집기에서 실행하는 용도가 아니다. Slate 재진입을 막아 에셋 임포트 중 중복 실행을 방지한다.
- `Scripts/InspectFireStationCourtyard.py`: 저장본 배치, 실제 지형 높이, 담장 접합과 의도한 출입부를 확인한다. 자동 이동 또는 플레이 테스트는 수행하지 않는다.
- 아트 결과와 비교 화면: 위 자료 폴더의 `Review.html`.

새 에셋은 `/Game/Assets/SobanggunEnvironment/CourtyardReworkV001`에만 만든다. 기존 메시·재질·텍스처는 보존하며 액터의 재질 오버라이드를 사용한다. 이전 체크포인트의 로컬 에셋 SHA 목록과 비교 결과는 `AssetPreservation.json`에 기록한다. `Content/Assets/*`는 기존처럼 Git에서 제외되므로 새 에셋도 커밋에는 포함되지 않는다. 프로젝트를 다른 컴퓨터로 옮기려면 로컬 에셋을 함께 옮겨야 한다.

## 구현 근거와 확인 범위

UE 5.8 설치본 `LandscapeEdit.cpp`의 `LandscapeImportHeightmapFromRenderTarget`를 확인했다. 253×253 높이를 감마 변환 없이 R/G 두 채널에 나누어 그린 뒤 기존 Landscape 편집 레이어로 가져온다. 이 방식은 Landscape 액터·컴포넌트를 유지하며 실제 높이와 충돌을 함께 갱신한다. [Epic의 Landscape 높이 가져오기 API](https://dev.epicgames.com/documentation/unreal-engine/BlueprintAPI/Rendering/LandscapeImportHeightmapfromRend-)와 [LandscapeProxy Python API](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/LandscapeProxy?application_version=5.7)를 참고하고 설치 엔진 소스의 인자와 대조했다.

`Verification.json`은 7곳의 실제 지형 충돌 높이, 담장 78곳의 연결과 두 출입부를 확인한다. 기존 미션 패널·선택 미션 포탈·GameMode 설정은 유지한다. 시각 검토에는 같은 카메라의 수정 전후 화면과 작업 출입구·계단 확대 화면을 사용한다. 사용자 보행·상호작용 검토는 편집기 플레이 한 번에서 직접 진행한다.

식생, 주변 마을, 먼 배경 및 조명 연출은 이번 범위에서 추가하지 않았다. 현재 결과는 공간 밀도와 연결을 정리한 단계이며 최종 컨셉아트의 환경 밀도까지 완성한 상태는 아니다.
