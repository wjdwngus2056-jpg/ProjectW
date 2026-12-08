# 첫 미션 부위별 화재 — 2026-12-08

이 문서는 최초 블록아웃 39개 부위의 작업 이력이다. 현재 모델 건물 3종/129개 부위와 최신 검증은 [ModularBuildings.md](./ModularBuildings.md)를 따른다.

사용자 결정: 부분 파손·붕괴는 후속으로 두고, 건물 부위별 확산·진압과 점진적인 그을림을 먼저 만든다. 기존 구역 조합·목표 ID·근접 2/원거리 1·진압 지름길과 탈출 흐름을 유지한다. 목재 기둥·구간별 지붕·소품을 가연성으로 구성하며 벽면·흙·돌은 제외한다. 건물 완전연소는 그을린 형태와 기존 보행 충돌을 유지한다.

## 구현 전 조사와 선택

- [Epic Components](https://dev.epicgames.com/documentation/en-us/unreal-engine/components-in-unreal-engine): 상태는 기존 ActorComponent, 위치/충돌은 메시 컴포넌트가 소유하는 구성을 유지한다. 부위마다 Actor를 추가하는 대신 기존 구역 Blueprint 안에서 `FComponentReference`로 메시와 가연성 상태를 연결한다. 목표·AI·건물 공통 부모에 연소 판정을 복제하지 않는다.
- [Epic Custom Primitive Data](https://dev.epicgames.com/documentation/unreal-engine/storing-custom-data-in-unreal-engine-materials-per-primitive): 같은 머티리얼을 쓰더라도 메시별 CPD로 그을림/잔열/무늬를 독립 제어한다. 기존 `MF_FireScorch`와 CPD 0/1/2를 재사용하며 누적 손상은 진압·재발화로 복구하지 않는다.
- 웹은 현재 5.9로 표시된다. 실제 API는 설치된 UE 5.8.3의 `EngineTypes.h` (`FComponentReference`), `PrimitiveComponent.h` (CPD/충돌), `SimpleConstructionScript.h`/`SCS_Node.h` (편집 가능한 BP 컴포넌트)와 대조했다. 기존 표시/발화/진압 분리를 유지한다.

## 책임과 검증 범위

`UWFireStateComponent`는 자신의 표면 참조와 연소·재점화 상태를 소유한다. 단일 표면의 기존 Actor는 기본 호환 경로를 사용한다. 볼트·빔·범위 판정은 실제 맞은 PrimitiveComponent에서 가연성 부위를 선택하며, 범위의 전투 피해 중복 제거와 환경 부위 중복 제거를 분리한다. 확산은 같은 Actor의 다른 부위도 후보로 삼되 다른 벽/부위의 가림을 유지한다. 표현 컴포넌트는 지정 상태/메시만 갱신하며 미션 정지·재개는 모든 부위에 적용한다.

검증은 빌드, 저장 에셋/구역 경로 확인, 부위 선택·동일 건물 확산·독립 진압·벽 차단·그을림 보존의 좁은 공통 검사로 한정한다. 실제 전투/진압/구조/탈출은 플레이 창 하나에서 사용자가 확인한다. 자동 전투·반복 플레이·쿠킹·패키징은 하지 않는다. 결과는 구현 후 기록한다.

## 구현과 편집 위치

- 첫 미션의 중앙 가옥/우회로 창고와 고정 남쪽 가옥을 각각 기둥 4개·지붕 6구간·용마루 3구간으로 구성했다. 건물당 13개, 총 **39개** 표면이다. 지붕은 실제 쿼리 충돌로 물/화염 스킬을 받으며 기존 카메라 통과·비보행 정책을 유지한다.
- `BP_Zone_Alley`, `BP_Zone_Detour`, `BP_FirstMissionFarHouse`의 컴포넌트 목록에서 메시, 대응 `FireState_*`, `FirePresentation_*`를 편집한다. `FireState.SurfaceComponent`와 `FirePresentation.StateComponent`의 연결을 유지한다. 불연 벽·돌 기단·디딤돌은 상태를 갖지 않는다.
- 현재 블록아웃의 벽 덩어리에 기둥이 묻혀 있었으므로 벽을 기둥 안쪽 면까지 들여 실제 목재 표면을 노출했다. 기존 레벨 인스턴스의 원본 재질/Transform 오버라이드도 함께 갱신했다. 새로 배치한 BP의 기본값과 현재 맵 인스턴스를 모두 검사했다.
- `M_FirstMissionFire_Timber`, `M_FirstMissionFire_Roof`는 기존 블록아웃 색을 복제하고 `MF_FireScorch`를 연결한 별도 재질이다. CPD 0=누적 연소율, 1=표현 잔열, 2=부위별 무늬 시드. 진압해도 이미 생긴 그을림은 복구하지 않는다. 원본 공용 재질·기존 테스트 맵은 변경하지 않았다.
- 신규 부위의 연소 내구도 180초, 확산 반경 160cm·2초 간격·기본 15%는 **프로토타입 조정값**이다. 중앙 가옥의 기둥 한 곳은 초기 발화하며 나머지 건물 부위는 주변 불/화염 몬스터/실제 화염 스킬 명중으로 발화한다. 기존 초기 가연물·통로는 유지한다. 추가 소품도 같은 표면/상태 연결로 확장할 수 있다.
- 작성은 `ConfigureSectionFire.py`, 검토는 `InspectSectionFire.py`. 전체 첫 미션 재구성 도구도 부위별 화재 작성을 이어간다. 평상시 외형/수치 수정에는 생성 도구를 반복할 필요가 없다.

## 확인 결과와 한계

UE 5.8.3 Editor 최종 빌드 통과 (`SectionFireFinalBuild.log`). `ProjectW.Fire.SurfaceParts`에서 실제 물 볼트의 첫 충돌이 맞힌 부위만 진압하는 것, 부위별 CPD/손상 독립성, 진압 후 5초 재점화 금지, 같은 Actor의 다른 부위로 확산, 같은 건물 불연 벽의 차단, 미션 정지용 시뮬레이션 중단과 형상 유지가 통과했다. 최초 검사는 Water 태그가 없는 공용 볼트를 물 볼트로 사용해 진압 항목만 실패했다. 실제 `AS_Test_Bolt` 정의로 수정한 뒤 해당 검사만 다시 통과했으며 런타임 규칙은 완화하지 않았다 (`SectionFireSurfaceFinal.log`).

관련 기존 `BoltProjectile`, `SharedFireBolt`, `WaterBlast` 3개 검사도 통과했다 (`SectionFireAutomation.log`). 이것을 모든 스킬 유형이나 실제 맵의 전투 체감 검증으로 확대 해석하지 않는다.

새 프로세스의 저장본 검토는 39개 표면 참조·표현 상태 연결·재질/CPD·불연 벽·실제 기둥 노출·새 BP 배치 기본값을 확인했다. 실제 최신 기하에서 세 시드 조합의 목표 도달성·귀환 경로·진압 지름길과 서로 다른 동선도 다시 통과했다. 기존 목표 4개 ID·원거리 역할·거점 게시판/포탈·기존 테스트 맵 SHA-256을 보존했다. 상세 기록: [SectionFireReview.json](./SectionFireReview.json). commandlet 오류 0, 기존 `UCrowdManager/RecastNavMesh` 맵 전환 경고 2회다. Python 사용자 채널 enum은 설치 엔진의 `Enum.cast` 경로로 검사한다.

실제 한 판의 진압 조작·전투·탈출 완주와 화면 가림/확산 속도의 체감은 사용자 직접 플레이 확인 대상이다. 부분 파손·붕괴·건물 소실·필수 진압 수량·자동 전투·패키징은 추가하지 않았다.

## 단일 플레이 준비

2026-12-08 **23:47(KST)**에 시드 `0 / Courtyard`의 첫 미션을 `UnrealEditor -game` 창 **하나**로 열었다. `SectionFirePlay.log`에서 최신 NavMesh 확인 → 목표 `0/4` 등록 → 미션 시작을 확인했고 잘못된 표면/표현 참조 또는 머티리얼 컴파일 오류는 나타나지 않았다. 부위 이름이 구분된 지붕·기둥의 확산 로그와 실제 게임 창의 화염 표시를 확인했다. 화면 관찰 시 목표 `1/4`, 체력 `100/100`이었다. 게임 입력은 주입하지 않았으며 이를 한 판 완주·실제 사용자 진압 성공으로 간주하지 않는다. 같은 기능의 추가 창·자동 플레이·재실행 없이 사용자 결과를 기다린다.
