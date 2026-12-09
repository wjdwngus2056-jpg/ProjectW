# 첫 미션 관문과 환경 오브젝트 화재

2026-12-09 사용자 확정: **목재·지붕·소품은 가연성, 담장·벽과 석재는 불연**이다. 자연석·디딤돌·석재 포장·기단·계단까지 일괄 발화시키지 않는다.

## 구현과 기존 동작 재사용

외곽 대문과 내부 중문의 목재 기둥 4개·보 2개·지붕 2개, 총 8개 부위에 기존 `UWFireStateComponent`와 `UWFirePresentationComponent`를 각각 연결한다. 확산·물 스킬 진압·5초 재점화 대기·남은 연소 내구도·완전연소 판정은 기존 공통 경로를 그대로 사용한다. 관문은 처음부터 강제 발화시키지 않고 주변 가연물과 화염 명중에서 발화한다. 관문의 기본 내구도는 180, 확산 반경 160cm·주기 2초·확률 15%이며 Details에서 조정한다.

기존 세 건물의 129개 화재 부위는 유지한다. 장비대 소품 3개와 중문의 적재물 1개는 기존 화재 상태를 재사용하고 실제 Body 표면을 명시적으로 연결한다. 배치된 담장과 석재에는 화재 상태를 추가하지 않는다. 그을림 재질은 기존 PBR의 BaseColor/Roughness/Normal/Metallic과 공용 그을림 함수를 사용하는 복제본이며 `Content/Mission/FirstMission/Materials/Modular`에 저장한다. `Content/Assets` 원본과 Git 제외 정책은 유지한다.

[Epic Components](https://dev.epicgames.com/documentation/en-us/unreal-engine/components-in-unreal-engine)의 ActorComponent 조합과 동적 등록 방식을 기존 부위별 화재 구현에 맞춰 사용했다. 웹은 현재 5.9로 표시되며 실제 API는 설치된 UE 5.8.3의 `ActorComponent.cpp`, `EngineTypes.h/.cpp`와 대조했다. 생성 부위는 Blueprint 멤버 이름이 없으므로 `FComponentReference.PathToComponent`로 저장·로드 가능한 연결을 만든다. 직결 약한 포인터인 `OverrideComponent`에만 의존하지 않는다. 시드를 재생성할 때 표현의 구독/Niagara → 화재 상태 → 메시 순으로 정리해 이전 부위 상태를 남기지 않는다. 미션 준비/종료 시 기존 GameMode가 모든 화재 부위를 정지·재개한다.

## 파괴와 길 개척의 후속 경계

완전연소 상태와 메시별 참조를 보존한다. 이번 작업으로 관문이 자동 붕괴하거나 기둥 충돌이 사라지지는 않는다. 후속 파괴 스킬은 명중한 **개별 부위**의 완전연소 상태를 읽어 잔해 제거·충돌 해제·NavMesh 갱신을 요청할 수 있다. 여러 부위를 소유하는 배치 Actor 전체를 파괴 대상으로 삼지 않는다.

벽 파괴는 가연성과 독립된 파괴 가능성으로 다룬다. 플레이어와 동료 NPC가 같은 스킬 실행/부위 판정을 재사용하는 방향이며, 실제 파괴 스킬·벽 내구도·붕괴·잔해·동료 NPC는 후속 범위다. 현재 필수 목표·탈출 조건과 화재 통로의 기존 개폐 규칙은 바꾸지 않는다.

## 검증

UE 5.8.3 에디터 빌드 통과 (`Saved/Logs/GateFireBuild.log`). 새 프로세스의 기존 `InspectLayoutRules.py` 검토에 저장/로드 참조, 각 시드의 8개 화재 부위와 표현의 고유 연결, 스킬 명중 충돌, 원본 PBR 텍스처 보존 검사를 포함했다. 9개 시드의 반복 재생성에서도 상태가 누적되지 않으며 담장·석재는 가연성 부위로 선택되지 않는다. 기존 129개 건물 부위, 목표 ID·적 구성·진입/탈출·3방향 최신 NavMesh 경로와 화재 우회를 유지했다. 결과는 [LayoutRulesReview.json](./LayoutRulesReview.json), 로그는 `Saved/Logs/InspectGateFire.log`다. 오류 0, 기존 맵 전환의 Recast/CrowdManager 경고 1로 완료했다.

2026-12-09 14:44 KST에 시드 1의 플레이 창을 하나 열었다 (`Saved/Logs/GateFirePlay.log`). 장식 생성과 최신 NavMesh 확인 뒤 미션이 필수 목표 0/4, 체력 100/100으로 시작했다. 14:44:58~14:45:03에 강제 발화나 플레이 입력 없이 관문 8개 부위 모두의 `Fire Ignited Actor=WFirstMissionLayoutRules_0`를 확인했다. 시작과 자연 전파 관찰 범위에서 Error/Fatal은 없었다. 창은 사용자 직접 확인을 위해 열어두었으며 실제 진압·구조·전투·탈출을 포함한 한 판 완료와 파괴 스킬은 이번 관찰로 검증했다고 보지 않는다.
