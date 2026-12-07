# FireStation Landscape와 연결 마당 — 2026-12-07

> 후속 자연석·석축 마감과 본관 뒤 담장 코너 수정을 적용했다. 현재 배치와 확인 기록은 [FireStationStonework.md](FireStationStonework.md)를 따른다. 아래 147개 액터/137개 모델 수는 최초 Landscape 전환 당시 기록이며, 보강 후에는 모델 256개·전체 267개다.

`/Game/Level/L_Prototype_FireStation`의 임시 지면 액터 `SG_TemporaryGround`를 제거하고 실제 `/Script/Landscape.Landscape`를 생성했다. 바닥 메시를 변형한 결과가 아니며 Landscape 모드의 Sculpt/Flatten/Ramp로 계속 편집할 수 있다. 기존 본관·부속동 2채·문루의 Blueprint 액터 및 개선 재질은 유지했다.

## 실제 지형과 배치

- 범위 126×126m, 253×253 정점, XY 간격 50cm. 63×63 quads/section, 1 section/component, 4×4 = 16 components 및 16 heightfield collision components.
- Landscape 원점 `(-6300,-6300,0)cm`, scale `(50,50,25.6)`. 16bit PNG에서 중립 높이 32768, 샘플 1단위는 0.2cm이다.
- 도착 마당 0m, 장비 작업 마당 1.2m, 생활 마당 2.4m, 본관 대지 3.6m. 건물의 원래 기단 높이는 이 위에 더해지며 건물을 세로로 늘리지 않았다.
- 넓은 계단 4개(본관은 2개 연속), 15cm 단높이·30cm 디딤폭·6m 너비. 불규칙 화강석 석축은 3m 모듈, 1.2m 높이로 반복·적층했다.
- 문루→작업 마당→본관의 주 진입 축, 생활 마당 분기, 남측 완만한 우회 진입로를 구성했다. 담장은 건물 뒤와 마당 경계에 나눠 놓았다.
- 게시판과 미션 패널은 작업 마당, 출동 포탈은 도착 마당에 배치했다. `Mission_Test`, 선택 미션 출동, 상호작용 거리, 기존 GameMode 설정을 유지했다.
- 에디터에서 마지막으로 저장된 PlayerStart `(-1214,-350,220)cm`와 사다리 회전 `(0,0,0)`을 보존하고 배치 명세에 반영했다.
- 식생은 추가하지 않았다. 진입부·생활 마당 가장자리·본관 뒤에 식재 여유 공간을 남겼다. 지면 재질은 배치 검토용 흙 표면이며 식생과 함께 표면/가장자리 표현을 보강할 수 있다.

## 파일과 제작 방식

새 석축/계단과 지표 재질: `/Game/Assets/SobanggunEnvironment/FireStationTerrain/{Mesh,Material,Texture}`. 기존 GroundProxy 에셋 파일은 제작 이력으로 남지만 레벨에 배치된 액터는 없다.

원본, 높이맵, 새 Blender 파일, FBX, 레벨 변경 전 백업, 적용/확인 기록과 실제 에디터 촬영 이미지는 `D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001`에 있다. 백업 `before/L_Prototype_FireStation.umap`은 이번 지형 변경 직전의 개선 모델 적용본이다.

보조 메시 제작기 준비 중 기존 검토본의 일괄 루프가 함께 실행되어 중단한 이력이 있다. 검토용 NoticeBoard·BannerCloth·BannerPole·CornerWall FBX가 재생성되었으나 기존 57종 Unreal 에셋은 다시 임포트하지 않았다. 현재 소스 해시와 기존 임포트 해시의 차이는 같은 폴더의 `SourceRegenerationNote.json`에 기록했다. 기존 임포트 해시는 당시 적용 이력으로 유지한다.

재현 순서는 `BuildFireStationTerrain.py`(Blender), `PrepareFireStationTerrain.py`(Unreal), Landscape 모드의 **Import from File**로 `FireStation_253_Height.png` 가져오기, `GenerateFireStationTerrainLayout.py`, `ApplyFireStationTerrainLayout.py`(Unreal)이다. Apply는 기존 소유 태그의 배치를 재적용하므로 사용자가 후속으로 수동 수정한 배치를 덮어쓸 수 있다. 수동 변경 후에는 명세도 함께 갱신한다. 현재 저장본에서 조정된 사다리 회전은 보존했다.

## 확인 범위

최종 저장본 확인 통과: 총 147 액터 중 모델 배치 137개, 건물 4채의 메시 부재 110/60/60/63개, 실제 Landscape 1개 및 충돌 컴포넌트 16개. 마당 충돌 측정은 0.012/120.007/240.002/359.998cm로 목표 높이와 일치했다. 적용 직전 백업과 `Verification.json`을 함께 보존했다.

저장본을 별도 Unreal 프로세스로 다시 읽어 실제 Landscape·충돌 컴포넌트, Floor 액터 제거, 건물 부재 수·방향·배치, 기능 액터 설정과 상호작용 쿼리 보존을 확인한다. 실제 지형만 대상으로 충돌 질의하여 4개 마당 높이를 측정한다. `HitResult` 세부 속성이 UE 5.8 Python에서 비공개여서 공식 trace의 성공/None 반환과 종료 높이 이분 탐색을 사용한다. 자동 게임 입력·이동 테스트, 쿠킹/패키징은 하지 않았다. 사용자가 열어 직접 플레이한 창 외에 추가 플레이 창을 열지 않았다. 실제 통행감과 계단 이동의 최종 판단은 사용자 플레이 결과로 조정한다.

## 참고

Epic의 [높이맵 가져오기](https://dev.epicgames.com/documentation/en-us/unreal-engine/importing-and-exporting-landscape-heightmaps-in-unreal-engine), [Landscape 기술 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-technical-guide-in-unreal-engine)와 설치된 UE 5.8.3 `LandscapeEditorDetailCustomization_NewLandscape.cpp`의 기본 Import 경로를 따랐다. 에디터 기본 기능으로 실제 Landscape를 생성하여 별도 런타임 모듈/플러그인을 추가하지 않았다. 촬영은 [Take High Res Screenshot](https://dev.epicgames.com/documentation/unreal-engine/BlueprintAPI/Automation/TakeHighResScreenshot)을 사용한 실제 에디터 뷰포트다.
