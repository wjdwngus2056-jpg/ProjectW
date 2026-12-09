# 첫 미션 관문과 환경 오브젝트 화재

2026-12-09 사용자 확정: **목재·지붕·소품은 가연성, 담장·벽과 석재는 불연**이다. 자연석·디딤돌·석재 포장·기단·계단까지 일괄 발화시키지 않는다.

## 구현과 기존 동작 재사용

외곽 대문과 내부 중문의 목재 기둥 4개·보 2개·지붕 2개, 총 8개 부위에 기존 `UWFireStateComponent`와 `UWFirePresentationComponent`를 각각 연결한다. 확산·물 스킬 진압·5초 재점화 대기·남은 연소 내구도·완전연소 판정은 기존 공통 경로를 그대로 사용한다. 관문은 처음부터 강제 발화시키지 않고 주변 가연물과 화염 명중에서 발화한다. 관문의 기본 내구도는 180, 확산 반경 160cm·주기 2초·확률 15%이며 Details에서 조정한다.

기존 세 건물의 129개 화재 부위는 유지한다. 장비대 소품 3개는 기존 화재 상태를 재사용하고 실제 Body 표면을 명시적으로 연결한다. 중문의 진압 전용 적재물은 아래 사용자 피드백에 따라 제거했다. 배치된 담장과 석재에는 화재 상태를 추가하지 않는다. 그을림 재질은 기존 PBR의 BaseColor/Roughness/Normal/Metallic과 공용 그을림 함수를 사용하는 복제본이며 `Content/Mission/FirstMission/Materials/Modular`에 저장한다. `Content/Assets` 원본과 Git 제외 정책은 유지한다.

[Epic Components](https://dev.epicgames.com/documentation/en-us/unreal-engine/components-in-unreal-engine)의 ActorComponent 조합과 동적 등록 방식을 기존 부위별 화재 구현에 맞춰 사용했다. 웹은 현재 5.9로 표시되며 실제 API는 설치된 UE 5.8.3의 `ActorComponent.cpp`, `EngineTypes.h/.cpp`와 대조했다. 생성 부위는 Blueprint 멤버 이름이 없으므로 `FComponentReference.PathToComponent`로 저장·로드 가능한 연결을 만든다. 직결 약한 포인터인 `OverrideComponent`에만 의존하지 않는다. 시드를 재생성할 때 표현의 구독/Niagara → 화재 상태 → 메시 순으로 정리해 이전 부위 상태를 남기지 않는다. 미션 준비/종료 시 기존 GameMode가 모든 화재 부위를 정지·재개한다.

## 파괴와 길 개척의 후속 경계

완전연소 상태와 메시별 참조를 보존한다. 이번 작업으로 관문이 자동 붕괴하거나 기둥 충돌이 사라지지는 않는다. 후속 파괴 스킬은 명중한 **개별 부위**의 완전연소 상태를 읽어 잔해 제거·충돌 해제·NavMesh 갱신을 요청할 수 있다. 여러 부위를 소유하는 배치 Actor 전체를 파괴 대상으로 삼지 않는다.

벽 파괴는 가연성과 독립된 파괴 가능성으로 다룬다. 플레이어와 동료 NPC가 같은 스킬 실행/부위 판정을 재사용하는 방향이며, 실제 파괴 스킬·벽 내구도·붕괴·잔해·동료 NPC는 후속 범위다. 현재 필수 목표·탈출 조건은 유지한다.

## 사용자 피드백: 화재와 통행 분리 — 2026-12-09

진압하면 적재물이 낮아지고 재발화하면 원래 크기로 돌아오는 진압 전용 통로는 사용하지 않는다. `FM_FireShortcut_Temporary` Actor 전체를 첫 미션에서 삭제해 모델·숨은 `PassageBlocker`·Null 내비게이션 영역을 함께 제거한다. 배치기에서도 해당 Actor 참조·필수 조건·개구 배치·충돌 검사 예외를 제거했다. 작성 스크립트는 이전 저장본의 해당 Actor를 정리하고 새로 만들지 않는다. 이전 `AWFirePassage` 클래스/BP는 과거 프로토타입 호환용으로만 남으며 현재 첫 미션에서는 사용하지 않는다.

[Epic 충돌 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/collision-in-unreal-engine)와 [NavMesh 갱신 안내](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine)를 설치된 UE 5.8.3의 `ShapeComponent.cpp`/`PrimitiveComponentPhysics.cpp`와 대조했다. `bDynamicObstacle`의 NavArea 수정은 보이는 메시와 별개이므로 외형만 감추거나 스케일만 고치는 대신 차단 Actor 자체를 제거한다. 생성된 관문의 화재 표현은 공통 FirePresentation의 화염/그을림만 갱신하며 개구 충돌을 전환하지 않는다. 내비게이션 검사에 중문 중심과 양쪽 접근점을 포함하고, 기존 검토 도구는 진압 전후 길이 차이 대신 두 관문의 4m 직접 통과 경로를 확인한다.

사용자는 불이 붙은 관문을 통과하거나 진압 후 통과하는 선택을 하게 된다. 화재 피해와 전소 후 붕괴로 생기는 물리적 잔해·길 막힘은 후속 기능이며 이번 변경에서 피해나 붕괴를 구현하지 않는다. 전소 전 발화/진압/재점화만으로 건물의 형상을 복원하거나 통행을 인위적으로 잠그지 않는다.

### 차단 제거 검증

UE 5.8.3 Editor 빌드 통과 (`Saved/Logs/GateTraversalBuild.log`). `ConfigureLayoutRules.py`로 차단 Actor를 제거하고 저장한 뒤 새 프로세스의 기존 `InspectLayoutRules.py`를 통과했다 (`Saved/Logs/InspectGateTraversal.log`). 저장본에 `AWFirePassage`가 없고 관문 부위 8개·건물 부위 129개·기존 필수 목표/적/출동 흐름을 유지한다. 9개 시드의 형상 재현성 검토와 시드 0/1/2의 최신 NavMesh 목표·출입구·귀환 검토가 통과했다. 양쪽 관문을 가로지르는 4m 경로는 세 시드 모두 400~400.17cm로, 진압이나 담장 측면 우회 없이 직접 연결된다. 관문 앞 UCX 충돌 검사에는 적재물 예외가 없다. 오류 0, 기존 맵 전환 Recast/CrowdManager 경고 1이다. 전체 결과는 [LayoutRulesReview.json](./LayoutRulesReview.json)에 기록한다.

2026-12-09 14:56 KST에 수정본 시드 1의 플레이 창 하나를 열었다 (`Saved/Logs/GateTraversalPlay.log`). 구조물·장식 생성 뒤 최신 NavMesh의 출입구/관문 지점 15개와 목표 7곳을 확인하고 필수 목표 0/4로 정상 시작했다. 실제 화면에서도 중문 개구의 적재물이 제거된 것을 확인했다. 에이전트의 이동·전투·진압 입력은 주입하지 않았으며 사용자 직접 테스트용 창을 유지한다. 진압/재점화의 수동 확인과 한 판 완료는 사용자 피드백 대상이다.

## 이전 검증 — 인위적 차단 제거 전

UE 5.8.3 에디터 빌드 통과 (`Saved/Logs/GateFireBuild.log`). 새 프로세스의 기존 `InspectLayoutRules.py` 검토에 저장/로드 참조, 각 시드의 8개 화재 부위와 표현의 고유 연결, 스킬 명중 충돌, 원본 PBR 텍스처 보존 검사를 포함했다. 9개 시드의 반복 재생성에서도 상태가 누적되지 않으며 담장·석재는 가연성 부위로 선택되지 않는다. 기존 129개 건물 부위, 목표 ID·적 구성·진입/탈출·3방향 최신 NavMesh 경로와 화재 우회를 유지했다. 결과는 [LayoutRulesReview.json](./LayoutRulesReview.json), 로그는 `Saved/Logs/InspectGateFire.log`다. 오류 0, 기존 맵 전환의 Recast/CrowdManager 경고 1로 완료했다.

2026-12-09 14:44 KST에 시드 1의 플레이 창을 하나 열었다 (`Saved/Logs/GateFirePlay.log`). 장식 생성과 최신 NavMesh 확인 뒤 미션이 필수 목표 0/4, 체력 100/100으로 시작했다. 14:44:58~14:45:03에 강제 발화나 플레이 입력 없이 관문 8개 부위 모두의 `Fire Ignited Actor=WFirstMissionLayoutRules_0`를 확인했다. 시작과 자연 전파 관찰 범위에서 Error/Fatal은 없었다. 창은 사용자 직접 확인을 위해 열어두었으며 실제 진압·구조·전투·탈출을 포함한 한 판 완료와 파괴 스킬은 이번 관찰로 검증했다고 보지 않는다.
