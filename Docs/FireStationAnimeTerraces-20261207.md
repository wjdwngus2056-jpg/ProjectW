# FireStation 애니메이션풍 바닥과 석축 단차 — 2026-12-07

사용자가 캐릭터·불 이펙트와 어울리는 애니메이션풍 환경, 흙 비탈을 석축으로 가린 명확한 단차를 요청했다. 기존 `feature/firestation-courtyard-rework` 브랜치에서 진행했으며 새 커밋이나 LFS 설정 변경은 하지 않았다.

## 변경

- 실제 Landscape의 0/1.2/2.4/3.6m 마당은 평탄하게 유지한다. 기존 높이장의 완만한 마당 경사와 주변 언덕을 정리하고, 단차의 보이는 면을 기존 돌 석축으로 감쌌다. 50cm 격자의 경사 연결은 석축 두께 안에 숨긴다.
- 본관 앞·생활마당 앞과 측면·진입마당 양옆의 열 개 구간을 연결했다. 바깥 담장 밑에도 지형 높이에 맞는 석축을 배치해 노출된 흙 경사를 가렸다.
- 노란 얼룩과 밝은 자갈 띠를 제거하고 낮은 대비의 다짐흙 색면, 옅은 통행 흔적과 미세한 표면 요철을 사용한다. 조명은 변경하지 않는다.
- Blender에서 판석 다섯 종류를 만들었다. 각 94삼각형, 닫힌 메시와 UCX 한 개, 단일 재질, 정점 색으로 구성한다. 18개 디딤돌을 교체하고 약 8cm 묻어 윗부분 약 5cm만 드러냈다. 광물 입자 텍스처 대신 큰 면과 짧은 베벨을 사용한다.
- 기존 건물 네 동과 미션 패널·포탈·PlayerStart의 위치/설정은 유지한다. 작업용 출입구 바깥은 3m 폭 계단으로 연결한다.

## 제작 자료와 적용

- 자료 폴더: `D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001`.
- 변경 직전 레벨/배치: 위 폴더의 `before`. `before/Assets.json`은 당시 로컬 에셋 SHA 목록이다. 기존 파일을 덮어쓰지 않는 방식으로 새 에셋을 만든다.
- 새 Unreal 경로: `/Game/Assets/SobanggunEnvironment/AnimeTerracesV001`. 이전 모델·재질·텍스처는 보존한다. `Content/Assets/*`는 기존처럼 Git 제외 상태다.
- `Scripts/GenerateFireStationAnimeTerrain.py`: 지형 높이·석축 배치·바닥 색상/요철 자료.
- `Scripts/BuildFireStationAnimePavers.py`: Blender 판석 원본과 FBX. 수정 가능한 `.blend`는 자료 폴더의 `assets/AN_Paver1`부터 `AN_Paver5`에 있다.
- `Scripts/ApplyFireStationAnimeTerrain.py`: 전용 경로 임포트와 배치 적용. 기존 적용기의 액터/기능 보존 로직을 재사용한다.
- `Scripts/ReviewFireStationAnimeTerrain.py`: 별도 오프스크린 에디터에서 같은 카메라의 전후 화면을 촬영하고 저장본을 확인한 뒤 해당 편집기를 종료한다. 사용자 편집기에서 실행하는 용도가 아니다.
- `Scripts/InspectFireStationAnimeTerrain.py`: 저장본의 배치·일곱 지점 지형 높이·열 개 석축 구간의 면 연결·판석 교체 및 건물/기능 위치 보존을 읽어 확인한다. 자동 이동/전투를 수행하지 않는다.

`Review.html`과 `Verification.json`, `AssetPreservation.json`에 실제 화면과 확인 결과를 남긴다. 사용자 확인용 플레이는 한 번만 열며 입력을 자동화하지 않는다.

실제 초기 플레이 화면에서 문루 지붕이 캐릭터를 가리는 점을 확인했다. 기존 PlayerStart는 유지했으며 플레이를 반복하거나 자동으로 캐릭터를 이동하지 않았다. 시작 지점과 카메라 가림 처리는 후속으로 조정할 사항이다.

## 적용 근거와 범위

Landscape는 [높이장으로 지형을 저장하는 방식](https://dev.epicgames.com/documentation/unreal-engine/landscape-overview?lang=en-US)이므로 마당의 경사 격자를 석축 두께 안에 두고, 보이는 수직 면은 메시로 처리한다. 설치 UE 5.8의 Landscape 높이 가져오기 API를 재사용한다. 표면은 [Epic의 Base Color·Roughness 재질 기준](https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine)을 유지하면서 색상/요철의 대비와 표현 밀도를 낮췄다. 전역 셀 셰이딩, 외곽선 후처리, 캐릭터·화재 이펙트 변경은 포함하지 않는다.

식생·주변 마을·원경은 후속 작업이다. 이번 변경은 환경 전체의 최종 아트 완성을 뜻하지 않는다.
