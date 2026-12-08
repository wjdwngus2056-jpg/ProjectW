# 첫 미션 파이어 볼트와 원거리 화염 적

기준: `develop 0902cb8`, `feature/first-mission-ranged-enemy`, UE **5.8.3**. 시작 작업 트리 깨끗함.

## 구현 전 조사와 적용

- [Epic Behavior Tree 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/behavior-tree-in-unreal-engine---user-guide): 트리·Blackboard·공용 Task는 유지하고 기존 Controller의 사거리 접근/정지와 공용 스킬 요청을 확장한다. 웹의 5.8 지정 URL은 조회 실패, 현재 페이지는 5.9로 표시된다. 설치된 5.8.3의 `AISense_Sight.cpp`에서 대상 가시성 트레이스와 프로젝트의 `BTTask_WAction` 인스턴스 메모리 사용을 대조했다.
- [Epic ProjectileMovement API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UProjectileMovementComponent?application_version=5.8): 설치 엔진의 `ProjectileMovementComponent.h/.cpp`에서 UpdatedComponent 스윕과 OnProjectileStop 경로를 확인했다. 비유도·무중력 직선 탄과 첫 차단 충돌을 유지해 엄폐와 횡이동 회피를 허용한다.
- `UWAbility`의 준비→커밋 재검증→종료, 실행 ID와 객체 타이머 정리를 재사용한다. `UWAbility_Bolt`에 선택 사거리·예고를 두고 파이어 볼트는 데이터 전용 Blueprint로 만든다. 종류별 중앙 분기·GAS·새 Runtime 모듈은 추가하지 않는다.
- 기존 플레이어 루트/메시는 `SkillProjectile`을 무시하며, 별도 `ProjectileHitCapsule`이 해당 채널만 차단한다. 이 이동/피격 분리를 유지한다. 사전 발사 경로와 실제 볼트 이동은 같은 시전자·같은 팀 Pawn 제외 정책을 사용하며 최종 피해 승인은 기존 Health/CombatTeam 경로를 사용한다.

## 편집 위치와 전투 역할

| 설정 | 에디터 위치 |
| --- | --- |
| FireBolt ID·Fire 태그·피해·쿨다운·1200cm 사거리·0.65초 예고·발화 +20%p | `/Game/AbilitySystem/Bolts/AS_FireBolt` |
| 주황색 임시 몸체·650cm/s 속도·충돌 구·기본 수명 | `/Game/Actors/Projectile/BP_FireBolt` |
| 예고 선·발사/명중 Niagara·사운드 | `DT_AbilityCues`의 `FireBoltWindup/Launch/Impact` |
| 시야·이동 속도·기존 공용 BT | `/Game/AI/Prototype/DA_FirstMissionRanged` |
| 화염 적 장착 | 첫 미션의 기존 `FM_DesignatedThreat02_Temporary` 인스턴스 Skills |

예고·탄·명중은 **테스트용 임시 표현**이다. 예고 방향은 요청 때 고정되고 발사 뒤 유도하지 않는다. 명시적 대상 요청은 시작·커밋에 생존·적대·사거리·엄폐를 검사한다. 커서 표면 요청은 바닥/환경도 겨냥할 수 있으며 실제 탄의 비행 거리만 제한한다. 예고 중 취소·사망·교체·미션 종료는 공통 타이머와 지속 예고를 닫는다. 워터볼트의 사거리 0/예고 0 기본값과 기존 수명은 유지한다.

근접 적 두 체는 기존 접근·근거리 예고 공격을 유지한다. 화염 적은 1600cm 시야, 170cm/s 이동으로 접근한 뒤 약 900~1020cm에서 멈춰 쏜다. 벽에 가린 표적은 발사하지 않고, 인지 중 발사 경로만 막혔으면 더 접근한다. 시야를 완전히 잃으면 기존 인지 정책대로 대기하며 벽 너머 추적 정보는 새로 만들지 않는다.

기존 화염 액터를 교체하지 않으므로 `First_Threat02`, 시드 3개 후보의 Subject 참조와 처치 보고를 보존한다. 다른 테스트 맵의 화염 BP 기본 장착은 근접으로 유지한다. 출동·필수 목표·탈출·결과·귀환 코드는 변경하지 않는다.

## 검증 범위

| 확인 항목 | 결과와 한계 |
| --- | --- |
| UE 5.8.3 `ProjectWEditor Win64 Development` | 빌드 통과. `Saved/Logs/RangedEnemyEditorBuild.log` |
| `ProjectW.Skills.SharedFireBolt` | 실제 `AS_FireBolt`/투사체 에셋으로 플레이어 직접 장착·커서 표면 문맥, 적/동료 공용 Controller의 슬롯 선택, 서로 독립된 실행·쿨다운·같은 피해 경로 확인. 인지 후보는 테스트에서 주입하므로 실제 맵의 시야 획득을 증명하지 않는다. |
| 볼트 전투 경계 | 예고 전 탄 없음, 비행 후 횡이동 회피, 플레이어의 별도 피격 캡슐에서 1회 12 피해·위치 유지, 같은 팀 Pawn 통과, 요청 시 엄폐 거부, 예고 중 엄폐의 커밋 거부, 비행 중 첫 엄폐 충돌, 사거리 밖 거부, 실행 비활성화 후 지연 발사 없음, 비행 거리 제한 확인 |
| 환경 | 실제 표면 충돌 1회와 Fire 발화 스냅샷 확인. 발화 사례의 시전자 기본 확률만 100%로 고정하고 지속 확산은 켜지 않았다. 콘텐츠의 기본 확률은 변경하지 않았다. |
| 기존 `BoltProjectile`, `BoltDoesNotPushPlayer`, `AssetWiring`, `WaterBlast` | 4개 회귀 통과. 워터볼트의 바닥·작은 소품·벽 충돌/수명과 이동 캡슐 무시, 기존 빔 동작 유지 |
| 새 프로세스의 콘텐츠 검토 | 4개 목표 ID, 근접 2·원거리 1, `First_Threat02`의 기존 액터와 세 배치 Subject 참조, `First_EntryExit`, 기존 미션 맵 SHA-256·거점 패널·미션 행 보존 확인. `RangedEnemyReview.json`에 기록 |
| 세 배치의 이동 경로 | 에디터 NavMesh에서 21개 후보까지 완전 경로 확인. commandlet 로딩에는 에디터 프레임이 없으므로 기존 `UWAIAssetBuilder`로 로딩 잠금·등록을 처리하고 빌드한다. 구성 도구도 빌드 완료 후 맵을 저장한다. 이 검토 월드의 경로 확인을 실제 런타임 목표 등록이나 한 판 완주로 간주하지 않는다. |

`RangedEnemyAutomation.log`의 기존 4개 검사는 통과했다. 신규 사례는 마지막 환경 발사를 앞선 발사의 쿨다운 중 요청하여 처음 실패했고, 테스트가 남은 쿨다운을 기다리도록 수정했다. 해당 사례만 다시 실행한 `SharedFireBoltFinal.log`에서 통과했다. 런타임 코드를 우회하거나 콘텐츠 쿨다운을 낮추지 않았다. 에셋 검토는 `InspectRangedEnemyFinal.log`의 오류 0, 기존 `UCrowdManager/RecastNavMesh` 경고 1로 끝났다.

실제 플레이와 세 배치의 한 판 완주는 사용자 확인 대상이다. 좁은 요청·충돌 검증 이외에 콘텐츠 맵의 자동 전투·자동 완료·반복 플레이·쿠킹·패키징은 실행하지 않는다.

2026-12-08 17:34(KST)에 거점에서 시작하는 `UnrealEditor -game` 플레이 창 **하나**를 열었다. 창 조회에서도 게임 창 1개를 확인했고 게임 입력은 주입하지 않았다. 같은 창의 `FirstMissionRangedPlay.log`에서 정상 출동 후 `Seed=12291 / Variant=Courtyard / Subjects=7`, 목표 `0/4` 초기화와 미션 시작, 지정 적 3개 목표 개방을 확인했다. 사용자 조작 중 HUD `3/4`, 체력 `100/100`을 관찰했으나 이를 탈출·귀환 완료나 원거리 전투 체감의 확인으로 간주하지 않는다. 이후 재실행·추가 플레이 조작 없이 사용자 결과를 기다린다.

플레이어의 파이어 볼트 해금 조건과 스킬 트리 노드는 추가하지 않는다. 동일 정의를 직접 장착한 공용 실행 경로만 확인한다. 파이어 볼트 한 사례의 성공을 채널링·범위 지정·근접·회복/구조·소환·유도/다중 투사체 전체의 공용화 완료로 간주하지 않는다.

| 스킬 유형 | 이번 사례로 확인되는 범위 / 남은 확인 |
| --- | --- |
| 단발 직선 투사체 | FireBolt 한 정의를 플레이어·적·동료가 같은 활성화/예고/커밋/발사/충돌/피해/환경 경로로 사용. 실제 마우스 입력·전투 중 읽기·회피감은 사용자 플레이 확인 필요 |
| 채널링·빔 | 기존 WaterBlast 회귀만 통과. 이번 FireBolt를 근거로 모든 소유자의 유지 입력·대상 갱신·지속 비용 공용화를 완료했다고 주장하지 않음 |
| 범위·근접·회복·구조 | 기존 클래스와 기획을 보존. 각 타입의 위치/방향/아군 대상·취소/해제·효과 경로는 별도 사례로 확인 필요 |
| 소환·유도·다중 투사체·차지/콤보 | 이번 구현/검증 범위 밖. 특히 사거리→수명 환산은 현재 무중력·비유도 직선 탄을 전제로 함 |

## 사용자 피드백: 발사 순간 자기 탄과의 차단 겹침

2026-12-08 사용자가 몬스터 발사 순간 자기 메시와 충돌하는 듯한 현상을 보고했다. `IgnoreActorWhenMoving`은 해당 컴포넌트의 이동 질의에 적용되며 반대쪽 이동 컴포넌트도 별도 처리가 필요할 수 있다. [Epic UE 5.8 API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UPrimitiveComponent/IgnoreActorWhenMoving?application_version=5.8)와 설치 엔진 `PrimitiveComponent.h/.cpp`의 `MoveIgnoreActors` 사용을 대조했다.

기존 볼트는 시전자를 무시했지만 AI의 이동 캡슐은 `SkillProjectile`을 차단했다. 기존 공용 FireBolt 사례에 발사 직후 몸 안의 자기 탄을 포함한 이동 캡슐 차단 겹침 검사를 보강하자 수정 전 실패했다(`BoltCasterCollisionBefore.log`). 앞선 사례는 AI 이동을 끈 상태에서 투사체의 명중 경로만 확인해 반대 방향의 이동 질의를 놓쳤다.

`AWAICharacter`에 플레이어와 같은 전용 `ProjectileHitCapsule`을 추가했다. 이동 캡슐·스켈레탈 메시는 기존 `SkillProjectile`을 무시하고, 전용 QueryOnly 캡슐만 이를 차단한다. 전용 캡슐은 다른 채널을 무시해 보행을 막지 않으며 Blueprint의 몸체 캡슐 크기를 따른다. 기존 BP 응답이 덮어쓰지 않도록 인스턴스 초기화에서 이동/메시 응답을 확정하고 사망 때 피격 캡슐도 닫는다. 새 채널·전역 CollisionProfile 변경이나 BP 재저장은 필요하지 않다.

UE 5.8.3 Editor 빌드와 관련 5개 검사를 통과했다(`BoltCasterCollisionBuild.log`, `BoltCasterCollisionAfter.log`). 저장된 화염 BP의 시각 메시 `NoCollision`, 이동 캡슐 Ignore, 상속된 별도 피격 캡슐 Block 및 보행 Ignore를 확인했다. 자기 탄 차단 겹침은 사라졌으며 플레이어→적·동료→적·적→플레이어의 명중은 모두 `ProjectileHitCapsule / self=0 / penetrating=0`으로 확인했다. 아군 통과·벽 차단·회피·기존 워터볼트와 빔 검사도 유지했다.

`FireBoltLaunch`의 작은 발사 섬광은 기존 정의대로 시전자 위치에 재생한다. 실제 충돌은 새 `LogWSkills Verbose`의 `Bolt impact` 행에서 맞은 Actor/Component와 `self`, `penetrating`으로 구분한다. 발사 연출을 숨겨 충돌 문제를 처리하지 않았다. 이번 실행 중 별도로 나타난 `DT_AbilityCues`, `DT_MissionDefinition`, `DT_UIScreens` 바이너리 변경은 덮어쓰거나 수정 커밋에 포함하지 않는다.
