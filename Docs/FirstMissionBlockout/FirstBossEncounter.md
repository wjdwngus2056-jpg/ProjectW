# 첫 보스 전투 작업 기록

기준: `develop be65e0e`, 전용 `feature/first-boss-encounter`, 설치 UE **5.8.3** (CL 58210709). 시작 작업 트리 깨끗함. 개발 순서는 첫 보스 → 엘리트 강화석 성장 → 동료 시스템이며 이 변경은 첫 보스에 한정한다.

## 구현 전 조사 · 2026-12-09

코드·에셋 변경 전에 상위 AGENTS.md, 게임 기획, 코드 구조 가이드, 스킬 시스템 설계, 프로토타입 로드맵 및 `FirstMissionBlockout/RangedEnemy.md`를 읽었다.

- [Epic Gameplay Timers](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-timers-in-unreal-engine): 객체 바인딩 delegate와 월드 TimerManager를 사용한다. 자체 Ability의 `ClearAllTimersForObject`와 실행 ID 검증을 그대로 사용하여 준비·연사·지속 피해 콜백을 취소한다. 0초 타이머는 실행 예약이 아닌 해제이므로 즉시 실행 경로를 별도로 둔다.
- [Epic Event Dispatchers](https://dev.epicgames.com/documentation/en-us/unreal-engine/event-dispatchers-in-unreal-engine): 공격 판정이 소유한 값 스냅샷을 BlueprintAssignable multicast로 알린다. Blueprint는 구독 후 현재 스냅샷을 받아 UI/월드 표현을 구성한다. UI의 수신 여부가 판정에 영향을 주지 않는다.
- [Epic Decal Actors](https://dev.epicgames.com/documentation/unreal-engine/decal-actors-in-unreal-engine): 데칼의 투영 상자와 실제 원형/사각 판정을 구분한다. 이번에는 중심·회전·크기·발동/끝 시각과 종료 사유의 계약만 제공하고, 특정 데칼 머티리얼·위젯을 전투 코드에 연결하지 않는다.
- [Epic Implementing Projectiles](https://dev.epicgames.com/documentation/en-us/unreal-engine/implementing-projectiles-in-unreal-engine): 기존 볼트의 충돌 구·ProjectileMovement 스윕·최초 차단 충돌 경로를 연사에서도 재사용한다. 별도 히트스캔/직접 피해로 대체하지 않는다.
- 웹의 `application_version=5.8` 주소 일부는 조회에 실패했으며 현재 본문은 5.9로 표시되었다. 설치된 5.8.3의 `Engine/Public/TimerManager.h`(CreateUObject/ClearAllTimersForObject), `Private/Actor.cpp`(SetLifeSpan/LifeSpanExpired/EndPlay), `Private/Components/ProjectileMovementComponent.cpp`(bSweepCollision/SafeMoveUpdatedComponent/OnProjectileStop)를 대조했다. 수명 만료는 Destroy/EndPlay 정리로 수렴시킨다.

## 채택한 경계

- 일반·엘리트·보스 모두 자체 Ability와 소유 SkillComponent의 예고 계약을 사용한다. 실행 식별자와 개별 예고 식별자를 함께 사용한다.
- 첫 미션의 시드·배치·지정 적은 수정하지 않는다. 별도 보스 검증 미션을 만든다. 보스는 기존 CombatTarget의 최초 사망 보고, MissionObjective, 필수 목표·탈출 경계를 사용한다.
- 짧은 3×3 화재는 임시 타일 Actor에 기존 FireState/FirePresentation을 조합한다. 타일의 발화·물속성 명중 진압은 공용 경로를 사용하고, 장판 수명·피해·정리는 Ability가 소유한다. 일반 맵 타일을 발화/복구/삭제하지 않으며 장판에서 주변으로 확산하지 않는다.
- 개발 확인은 기존 Cue·화염 표현과 LogWSkills/LogWFire를 사용한다. 최종 공격 예고 아트와 데칼 머티리얼은 후속 작업이다.

## 에디터 설정과 책임

| 설정 | 위치와 기본값 |
| --- | --- |
| 원형 폭발 | `/Game/AbilitySystem/Boss/AS_FirstBossExplosion`: 반경 600cm, 준비 1.15초, 피해 20, 쿨다운 5초 |
| 직선 연사 | `/Game/AbilitySystem/Boss/AS_FirstBossBurst`: Min/MaxBurstCount 3/5, BurstInterval 0.35초, 준비 0.65초, 피해 8, 사거리 1200cm |
| 내려찍기·짧은 장판 | `/Game/AbilitySystem/Boss/AS_FirstBossFireStomp`: CellSize 200cm × 3칸, LifetimeSeconds 2.5초, DamageInterval 0.5초, 피해 6, 준비 0.95초 |
| 장판 외형 | `/Game/Actors/Fire/Boss/BP_TemporaryBossFireTile`: 기존 `NS_FireLoop`·바닥 소재. 수명·무확산은 네이티브 전용 타일이 보장 |
| 보스 구성 | `/Game/Actors/AI/FirstBoss/BP_FirstBoss`: 기존 `WCombatTarget`, 체력 320, Skills의 AdditionalAbilityClasses에 세 정의 |
| AI 선택 | `/Game/AI/FirstBoss/DA_FirstBoss`: AttackAbilityIds 순환 목록. Controller별 다음 위치, 현재 거리·쿨다운으로 후보 선택 |
| 검증 미션 | `Mission_FirstBossValidation` → `/Game/Level/L_FirstBoss_Validation`: 구조 → 보스 활성화 → 보스 처치 → 입구 탈출 |

`UWAbility_GroundAttack`은 준비 때 판정의 중심·회전·영역을 고정하고 커밋 후 고유 실행만 자식에 맡긴다. 폭발은 동일 `FWAttackFootprint`의 원기둥 안에 **대상 Actor 중심**이 있는지 검사한다. 넓은 충돌 질의에 살짝 겹친 바깥 대상은 제외하고, 복수 피격 컴포넌트는 한 번만 피해를 준다. 높이 허용 범위는 지면에서 ±180cm이며 벽에 가린 대상은 기존 시야 기준으로 제외한다.

연사는 기존 `UWAbility_Bolt`가 한 실행 ID/쿨다운 안에서 같은 고정 원점·방향으로 발사한다. 공용 발사/명중 Cue, ProjectileMovement와 첫 차단 충돌, 팀·체력, 환경 명중 경로를 사용한다. 이미 발사된 탄은 독립 스냅샷으로 남고, 취소는 남은 발사만 닫는다. 미션 종료는 기존 월드 볼트 제거 경로도 실행한다. 일반 볼트는 Min/MaxBurstCount=1을 유지한다.

`UWSkillComponent::TryActivateAbility`는 장착 슬롯 외 초기 AI 공격 인스턴스도 관리한다. `HasActiveAbility`로 준비·연사·장판 중 새 공격을 막는다. 프로필의 목록이 비었으면 기존 기본·특수 슬롯 우선 정책을 유지한다. 보스 태그/클래스를 확인하는 중앙 분기나 세 번째 입력 슬롯은 추가하지 않는다. 향후 엘리트도 같은 목록을 사용할 수 있다.

## Blueprint 공격 예고 연결 계약

1. 표시할 Actor의 `WSkillComponent.OnAttackTelegraphChanged`에 바인딩한다.
2. 구독 직후 `GetActiveAttackTelegraphs`로 이미 준비/유지 중인 예고를 초기화한다.
3. **Source + ExecutionId + TelegraphId**를 키로 표시를 관리한다. Preparing은 예고, Active는 실제 발동, Finished/Cancelled는 즉시 정리다. 종료 알림 전에 목록에서도 제거한다.
4. Footprint의 Origin/Rotation/Extent를 그대로 사용한다. Circle의 X는 반경, Z는 반높이이고 Box는 XYZ 반크기다. SweptSphere는 X=중심 비행 거리, Y=충돌 구 반경이다. 투사체의 벽 충돌·횡이동 회피는 실제 탄이 결정한다.
5. StartedAt/ActivatesAt/EndsAt은 월드 게임 시간이다. Active 전이에서 실제 발동 시각과 예정 종료를 갱신하며, 종료/취소 시 EndsAt을 실제 종료 시각으로 보낸다. 연사는 RepeatCount/RepeatInterval도 전달한다.
6. `bUsesSubAreas`가 참인 장판은 SubAreas의 각 칸을 표시한다. 물로 끈 칸은 공용 FireState 상태 전이에서 즉시 목록을 갱신한다. 활성 단계의 빈 목록은 남은 화재 위험이 없음을 뜻한다.

전투는 수신자·위젯·데칼 에셋의 존재를 검사하지 않는다. 이번에는 새 임시 HUD/데칼/머티리얼을 만들지 않는다. 기존 볼트 선·발사/명중 Cue·화염 표현과 `LogWSkills`의 `AttackTelegraph Begin/Active/End`, `FireStomp Created/Cleared`로 개발 확인한다. 아래 사용자 피드백으로 개발용 월드 선 표시를 추가했다. 최종 원형/사각 예고의 화면 가독성·아트는 이 계약을 소비하는 Blueprint/데칼 작업에서 확인해야 한다. 기존 근접 공격의 임시 콘 표시는 이번에 교체하지 않았다.

## 짧은 화재와 기존 맵 화재의 경계

- 임시 타일은 별도 Actor 9개다. 기존 맵의 타일이나 부위별 FireState의 강도·내구도·목표를 수정하지 않는다.
- FireState의 초기 발화, 실제 물속성 명중 진압, 강도·재발화 대기와 FirePresentation을 재사용한다. 진압된 칸에는 즉시 위험 피해를 주지 않는다.
- 임시 타일에서 주변으로의 확산 확률은 0으로 보장한다. 수명보다 긴 재발화 대기와 충분한 연소 내구도를 두며 일반 화재의 완전연소를 장판 만료로 이용하지 않는다.
- Ability의 만료·취소·사망/미션 비활성화가 모든 타일을 Destroy한다. 각 Actor의 SetLifeSpan도 안전망으로 사용한다. EndPlay에서 충돌/화재 시뮬레이션을 닫고 기존 표현 컴포넌트가 Niagara를 즉시 정리한다.
- 피해 주기 콜백도 절대 만료 시각을 확인하므로 같은 프레임의 타이머 실행 순서에 따라 만료 뒤 추가 피해가 생기지 않는다.

## 통합 에디터 빌드

UE 5.8.3 `ProjectWEditor Win64 Development` 통과. `Saved/Logs/FirstBossEditorBuild.log`. UHT의 Blueprint 노출 구조와 전체 모듈 링크를 포함한다.

## 세 패턴·범위·취소·장판 정리 검증

`ProjectW.Skills.FirstBossEncounter`, `FirstBossAI`, 기존 `BoltProjectile`, `SharedFireBolt` 통과. 최종 전투 코드의 `Saved/Logs/FirstBossValidationFinal.log`에 각 Success가 기록된다.

- 예고 중 피해/타일 없음, 준비 후 원 안에 1회 폭발·원 밖 충돌 겹침 제외, 준비 중 시전자 이동에도 고정 범위 유지, 준비 취소 후 지연 피해 없음.
- 정확히 5개의 실제 볼트 충돌/피해, 발사 간격·준비 시간, 연사 도중 취소 후 추가 탄 없음. 저장 콘텐츠는 3~5 범위에서 발사 횟수를 선택한다.
- 실제 타일 충돌 폭 200cm, 9칸 생성, 공용 물 진압 후 해당 칸 피해·SubAreas 표시 중단, 수명 만료·활성 취소 시 9개 타일과 예고 제거, 오래된 콜백의 재생성 없음.
- 저장된 BP 보스의 공용 Controller가 폭발 → 연사 → 내려찍기를 선택하며, 공용 체력 사망 경로에서 장판과 예고를 즉시 정리한다. 인지 후보는 검사에서 주입했으므로 실제 시야 획득·길찾기 체감의 증거는 아니다.
- 기존 공용 볼트의 플레이어/적/동료 요청, 같은 팀 통과, 벽 차단, 횡이동 회피, 실제 표면 발화와 별도 피격 캡슐 경로를 유지한다.

## 보스 필수 목표·탈출 개방 검증

기존 `WCombatTarget`의 최초 사망 보고와 `WMissionObjectiveComponent` 등록/선행 목표를 사용한다. `FirstBossGate`에서 구조만 완료하면 1/2로 탈출이 잠겨 있고, 보스의 공용 피해·사망 처리 후 2/2가 되어 등록 탈출 지점의 기존 조건이 열린다. 중복 사망 보고와 먼 거리 탈출은 거부된다.

최종 `Saved/Logs/FirstBossMissionGateFinal.log`의 `FirstBossGate` Success / EXIT CODE 0을 확인했다. 앞선 묶음 검사의 미션 항목 실패는 아래 합성 월드 조건을 보강한 뒤 이 항목만 재확인했다. 전투 4개 항목은 `FirstBossValidationFinal.log`의 개별 Success를 기준으로 한다.

합성 월드에는 영구 보상 저장을 소유하는 LocalPlayer가 없으므로 실제 성공 수락·거점 왕복은 사용자 플레이 확인 대상이다. 검사 과정에서 AI 시스템 초기화와 UE 5.8.3 로컬 Controller 지정이 빠진 검증 월드 오류를 수정했다. 미션·보상·탈출 승인 코드를 우회하거나 조건을 완화하지 않았다.

## 콘텐츠 재로드·첫 미션 보존 검증

`ConfigureFirstBoss.py`가 새 맵과 데이터 전용 BP를 저장한다. `InspectFirstBoss.py`는 새 프로세스에서 목표·선행 조건·세 스킬·공용 프로필/투사체·NavMesh 경로를 읽기 전용으로 확인한다. 결과는 `FirstBossContentValidation.json`에 기록한다. 직선 검증장의 유효한 양끝 2개 경로를 허용하도록 에디터 NavMesh 보조 함수에 최소 점 수 인수를 추가했으며 기존 호출의 기본값 3은 유지한다.

첫 미션 맵, 기존 테스트 미션, 거점, 기존 FireBolt와 첫 미션 원거리 프로필의 SHA-256을 보존했다. 기존 미션 테이블 행은 바꾸지 않고 보스 검증 행만 추가했다. 기존 첫 미션의 시드·구조·지정 적 인스턴스는 변경하지 않았다.

## 사용자 플레이 확인

빌드/검사와 저장 검토 후 거점에서 시작하는 플레이 창 하나를 준비한다. 게시판에서 **첫 보스 전투 [검증 미션]**을 선택해 출동하고, 구조 → 보스 세 패턴·물 진압 → 보스 처치 → 입구 탈출을 확인한다. 실제 시야/회피감·한 판 성공·거점 귀환은 사용자 결과를 기다린다. 추가 플레이 입력·반복 자동 완주·쿠킹·패키징은 실행하지 않는다.

2026-12-09 16:12(KST), 거점에서 시작하는 `-game` 창 1개를 준비하고 `MissionBoard ready offers=3` / `Station Ready`를 확인했다. 사용자 피드백은 **연사와 내려찍기는 보이고 정상 동작하는 것 같지만 주변 폭발의 범위가 보이지 않아 테스트할 수 없다**였다. 한 판 성공/탈출·귀환 완료로 기록하지 않는다.

## 사용자 피드백 · 테스트 전용 범위 표시

사용자는 데칼 없이 테스트할 수 있는 범위를 요청했고, **테스트 단계에만 사용하며 실제 플레이에는 디자인한 데칼/범위 표시를 넣는다**고 확정했다.

- `w.Combat.DebugAttackTelegraphs 1`로 공용 스냅샷의 원/상자/발사 선을 월드에 그린다. 기본값은 **0(끄기)**이며 게임 설정/에셋 기본값에 켜짐을 저장하지 않는다.
- 이번 교체 검토 창만 시작 옵션에서 켠다. Preparing은 주황색, Active는 빨간색이다. 폭발 원은 실제 Footprint의 중심·600cm 반경을 사용한다. 장판은 진압된 칸을 제외한 SubAreas만 그린다.
- 지속 디버그 선이나 새 예고 타이머를 만들지 않는다. 현재 목록을 프레임마다 그려 종료·취소 후 바로 사라진다. 마지막 예고 종료 후 개발 표시용 Tick도 닫는다.
- 엔진의 `ENABLE_DRAW_DEBUG` 경계 밖에서는 그리기와 표시 Tick을 제외한다. 최종 표현용 위젯·데칼·머티리얼을 추가하거나 전투 규칙을 바꾸지 않는다.
- 현재 검토 게임 프로세스만 종료한 후 빌드하고 창 하나로 교체한다. 추가 게임 입력은 주입하지 않는다.

`FirstBossDebugDisplayBuild.log` 통합 에디터 빌드 성공. 옵션을 1로 켠 `FirstBossDebugDisplayValidation.log`의 FirstBossEncounter / FirstBossAI / SharedFireBolt 3개 검사와 EXIT CODE 0을 확인했다. NullRHI 검사는 표시 코드가 전투·취소를 바꾸지 않음을 확인하며, 실제 원의 가독성은 교체한 플레이 창에서 사용자 확인 대상이다.

2026-12-09 16:19(KST), 기존 검토 창을 닫고 보스 검증 미션을 직접 여는 창 **1개**로 교체했다. `FirstBossDebugUserReviewPlay.log`에서 `Mission_FirstBossValidation` 목표 0/2, 미션 시작, `w.Combat.DebugAttackTelegraphs = 1`을 확인했다. 게임 입력은 주입하지 않았으며 원의 가독성과 실제 탈출·귀환은 사용자 검토를 기다린다.

2026-12-09 사용자 검토 결과 **초기 버전 승인**을 받았고, 현재 버전을 `develop`에 머지하도록 요청받았다. 실제 한 판의 탈출·거점 귀환 완료 여부와 구분해 초기 전투 버전의 승인으로 기록한다. 후속 개발 순서는 엘리트 강화석 성장 → 동료 시스템 설계·구현이다.
