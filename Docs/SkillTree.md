# 미션 보상 재화와 스킬트리

작업 브랜치: `feature/SkillTree`, 최초 기준 `029b064` (PR #7). 인벤토리 PR #8 머지 뒤 `c00e7da` develop을 반영했다. 변경은 `W-Tree`에 한정한다.

## 표준 사례 조사와 선택

- [Epic UE 5.8 FTableRowBase](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FTableRowBase?application_version=5.8): 표준 행 상속과 `IsDataValid`를 사용한다. 행 자체의 ID·비용·효과·자기/중복 참조는 에디터 검증에서도 검사한다. 서로 다른 행의 누락 참조·순환은 동일한 도메인 `FWSkillTreeRules::Initialize`와 `UWSkillTreeLibrary::ValidateTable`에서 검사한다. 런타임 구매도 이 검사를 통과해야 한다.
- [Epic SaveGame](https://dev.epicgames.com/documentation/unreal-engine/saving-and-loading-your-game-in-unreal-engine?lang=en-US): `USaveGame`, `SaveGameToMemory`/`LoadGameFromMemory`, `SaveDataToSlot`/`LoadDataFromSlot`을 사용한다. 작은 메뉴 거래·탈출 정산이므로 동기 저장을 선택했다. 사용자 상태를 후보 사본에서 변경하고 저장·재읽기가 끝나야 게시한다. 일반 SaveGame API가 제공하지 않는 AttemptId 중복 방지와 이전 사본 보존은 아래 프로젝트 규칙이다. 대용량 진행/활동 중 자동 저장은 후속 비동기화 대상이다.
- [Stoneshard 공식 Skills](https://stoneshard.com/wiki/Skills), [공식 Steam 공지](https://store.steampowered.com/news/posts/?appids=625960&enddate=1638482964&feed=steam_community_announcements): 액티브·패시브 구분, 계열 전환, 선행 연결과 잠김/습득의 가독성만 참고했다. 아트·프레임·픽셀 스타일·노드 콘텐츠는 가져오지 않았다. 소방군의 청록·크림·황토색 비도트 임시 UMG를 코드로 구성한다.
- 로컬 UE 5.8 `Engine/Classes/Engine/DataTable.h`의 `FTableRowBase::IsDataValid`, `GameplayStatics.cpp`의 SaveGame 직렬화·슬롯 위임도 확인했다. 새로운 모듈이나 최상위 폴더는 추가하지 않는다.

## 요청·판정·소유권과 완료 장면

- 요청자: 구매/장착 ID는 화면 연결자, 성공 보상은 유효한 탈출을 승인한 미션 GameMode다.
- 승인자: `FWSkillTreeRules`가 선행·중복·잔액·효과·장착 자격을 검사한다. `UWPlayerProgression`이 저장을 포함한 거래를 직렬화한다. 미션 GameMode는 현재 시도·목표·생존·탈출 지점을 검증한다.
- 소유자: `UWPlayerProgression` LocalPlayerSubsystem이 플레이어별 영구 잔액·습득·장착 선택·지급 영수증을 소유한다. `UWLearnedSkillsComponent`는 Pawn 수명에서 구독과 실제 장착 적용만 맡는다. 쿨다운·실행 ID·체력·미션 목표·미션 한정 강화석은 영구 저장에 포함하지 않는다.
- 완료 장면: 실제 미션 성공 → 재화 저장 → 거점 메뉴에서 응급처치 습득·장착 → 다음 미션에 피해를 받은 뒤 우클릭으로 25 회복 → 숙련 습득 뒤 같은 실행으로 40 회복 → 재시작 후 잔액·습득·선택 유지. 인벤토리 PR의 공용 메뉴를 develop에 반영한 뒤 화면 등록과 사용자 플레이를 진행한다.

## 저장과 거래 규칙

- 저장은 `PlayerProgression_<LocalPlayerIndex>_0/1` 두 슬롯에 번갈아 전체 상태를 쓴다. CRC·형식 버전·Revision으로 완전한 최신 사본만 읽는다. 쓰는 동안 이전 정상 사본을 유지하고, 저장 실패 사본은 제거한다. 둘 다 손상되거나 지원하지 않는 버전이면 빈 상태로 덮어쓰지 않고 진행을 차단한다.
- 구매는 비용 차감과 습득을 같은 후보 상태에 반영한다. 저장 성공 후 한 번 상태를 게시한다. 재진입은 거부한다. 영수증과 잔액도 같은 저장 레코드다. 성공 저장 뒤 프로세스가 종료되어 결과 알림을 못 받아도 같은 AttemptId가 재지급되지 않는다.
- 성공 보상을 저장하지 못하면 성공/귀환을 확정하지 않고 탈출 대기를 유지한다. 실패 미션은 보상 API를 호출하지 않는다. 같은 AttemptId의 미션 ID·기본량이 다르면 재처리를 거부한다. 영수증은 임의로 삭제하거나 기간 정리하지 않는다.
- 병법의 재화 가산은 정수 basis point 합산 후 소수 재화를 버린다. 이전 영수증은 이후 습득한 병법으로 재계산하지 않는다. 잔액과 중간 연산의 int64 넘침은 거부한다. 이 합산·반올림 방식과 샘플 10%는 검증용 규칙이며 정식 밸런스 검토 대상이다.
- 저장의 정의에서 사라진 습득 ID·빠진 선행·잘못된 장착은 자동 삭제하지 않고 오류로 보존한다. 콘텐츠 ID 변경에는 명시적인 저장 이관이 필요하다. 후속 프로필 선택·클라우드 저장·협동 귀속·부정 조작 방지는 이번 범위가 아니다.

## 데이터와 표시 계약

- `AbilitySystem/Progression`: DataTable 노드, 효과 DataAsset, 선행 그래프·구매 규칙. 강화 단계도 별도 안정 노드 ID와 선행으로 표현한다. 기본 수치를 스킬 테이블과 중복 소유하지 않는다.
- `Systems/Progression`: 플레이어 영구 상태와 SaveGame 서비스. `Mission/WMissionDefinition.SuccessCurrencyReward`는 미션 기본 보상이다.
- `UI/SkillTree`: `FWSkillTreeView`/`FWSkillTreeNodeView` 값 계약과 ID 요청. 위젯은 도메인 객체를 조회하거나 잔액을 수정하지 않는다. `UWSkillTreeUIBridge`가 초기·재활성화·변경 값을 전달하며 종료에 구독을 해제한다.
- `Scripts/ConfigureSkillTree.py`는 이 기능 소유 에셋만 최초 생성하고 기존 에셋을 덮어쓰지 않는다. `RegisterSkillTree.py`는 인벤토리 PR #8의 기존 메뉴 행을 확인한 뒤 스킬트리 행만 추가한다. 미션은 `Mission_Test.SuccessCurrencyReward`에 샘플 100만 설정하며 기존 미션·화면 행의 다른 값을 보존한다.
- 화면 ID `Progression.SkillTree` → `UWSkillTreeWidget`/`UWMenuWidget`, `[K]`로 연다. 네 계열·ID 선행 연결·잠김/재화 부족/구매 가능/습득을 구분한다. 선택 노드의 구매와 액티브 장착은 연결자 요청이며, 기존 `UWMenuHost`가 비동기 로드·한 메뉴·닫기·입력 복원을 소유한다. Esc/K/I/닫기로 닫고 Pawn/월드/미션 결과에서 정리한다. 메뉴를 열어도 미션은 계속 진행하는 인벤토리의 기존 임시 정책을 유지한다.
- 액티브 선택은 현재 두 입력 슬롯을 사용한다. 응급처치는 특수 슬롯이므로 기존 우클릭 바닥 조준 요청에서도 사용할 수 있다. 재장착에 Ability ID별 쿨다운을 보존한다. 현재 기본 장착 스킬을 제거해 해금 전 진압이 막히게 만들지 않는다. 강화석과의 효과 후보/수명은 기존 Items 규칙 그대로이며 새 응급처치가 자동으로 강화석 지원 기능을 갖지는 않는다.

## 검증용 콘텐츠와 결정 대기

모든 노드·비용·회복 수치·쿨다운·병법 배율·미션 샘플 기본 보상은 **검증용 샘플**이다. 실제 재화명은 미정이라 화면은 ‘임무 보상 재화’로 표시한다. 초기 잔액은 0이며 가짜 성공이나 자동 무료 지급은 하지 않는다. 기존 기본 장착은 보존하고, 해금 액티브를 선택하면 해당 입력 슬롯의 기존 스킬을 교체한다.

현재 실효 예시: 기존 수속성 범위 술법, 기존 근접 공격, 자신을 실제 회복하는 응급처치 액티브, 응급처치 회복량 패시브, 이후 미션 재화 보상 패시브. 응급처치는 WATER 시스템이 없어서 비용을 가정하지 않는다. 정식 아군 회복·구조 속도는 별도 수신/실행 경로가 필요하다.

경험치와 정식 강화석 드롭 시스템은 이번 구현에 없다. 병법 노드로 가짜 효과를 등록하지 않는다. 해당 시스템의 보상/드롭 확정 시점에 플레이어의 영구 보정 스냅샷을 입력하고, 실제 지급·드롭 소유자가 중복·시도·수명·정수 처리 정책을 검증해야 한다.

정식 콘텐츠 투입 전에 정할 항목: 재화명·성공 보상량·개별 노드/비용·배율/상한/정수 처리·기본 스킬과 해금의 관계·구매/장착 가능 장소·프로필 귀속. 현재 독립 기반 구현을 막는 결정은 없으며 샘플을 확정 기획으로 승격하지 않는다.

## 검증 상태

- 독립 구현 UE 5.8.3 Development Editor 빌드 통과. `Saved/Logs/SkillTreeEditorBuild.log`.
- 단일 `ProjectW.SkillTree.Transactions` 검사 통과(1/1, 검사 내 오류·경고 0). 결과 `Saved/SkillTreeTests/index.json`. 선행/구매/중복 지급/넘침/저장 실패와 손상 사본 복구를 확인했다. 실제 액티브·패시브 플레이 성공을 뜻하지 않는다.
- 스킬트리 전용 에셋 생성·전체 그래프 검사 통과(종료 코드 0, 요약 오류·경고 0). `Saved/Logs/SkillTreeConfigure.log`. Python 출력 배열 규약을 반영했다.
- 첫 headless 에디터 시작에서 Git 제외 로컬 콘텐츠가 빠져 스켈레톤/애니메이션 로드 오류가 있었다. 원본 `Content/Assets`의 23개 파일을 읽기·복사만 하여 `W-Tree/Content/Assets`에 준비했다. 이후 에셋 생성은 오류·경고 없이 통과했다. 원본은 수정하지 않았으며 이 개발 콘텐츠 사본은 기존 Git 제외 규칙을 유지한다.
- 인벤토리 공용 메뉴 통합·등록 에셋 재검사: UE 5.8.3 통합 빌드 통과, `SkillTreeRegister.log`/`SkillTreeAssetAudit.log` 종료 코드 0, 요약 오류·경고 0. 검사 결과 `Saved/SkillTreeAssetAudit.json`. 실제 사용자 플레이는 대기 중이다.
- 사용자 플레이 창은 다른 기능 채팅의 테스트 창과 중복해서 열지 않는다.
- 2026-12-05 14:56 KST: 다른 Unreal 플레이 프로세스가 없음을 재확인하고 `W-Tree` 거점의 사용자용 창 하나를 열었다. `SkillTreeUserPlay.log`에서 영구 상태 초기화(잔액 0·습득 0)와 거점 맵 준비를 확인했다. 화면 조작·구매·실제 회복·성공 왕복은 사용자 결과 대기이며 추가 플레이 창은 열지 않는다.
- 패키징은 이번 기본 검증 범위에 포함하지 않는다.

## 사용자 플레이 확인 순서

1. 거점에서 `[K]`를 열어 초기 잔액 0, 네 계열 전환, 인명구조의 응급처치 숙련 잠김·연결선을 확인하고 Esc로 닫는다.
2. 기존 구출·지정 적 처치·탈출을 실제 완료한다. 거점의 이전 결과에 샘플 재화 100, `[K]` 잔액 100이 표시되는지 확인한다. 실패에는 재화가 없어야 한다.
3. 인명구조에서 응급처치만 20에 배우고 액티브 장착한다. 다음 출동에서 적에게 피해를 받은 뒤 바닥을 가리켜 우클릭하면 실제 체력이 25 회복되어야 한다(최대 체력에서 사용 거부, 쿨다운 8초).
4. `[K]`에서 선행이 열린 응급처치 숙련을 30에 배우고 닫는다. 다음 유효한 응급처치는 40 회복되어야 한다. 최대 체력으로 제한되므로 체력이 60 이하일 때 비교한다. 메뉴 동안 미션은 멈추지 않는다.
5. 병법 샘플을 습득한 뒤 이후 성공 보상이 110인지 확인한다. 과거 성공 영수증과 잔액을 소급 재계산하지 않는다. 이미 습득한 노드는 다시 비용을 지불할 수 없어야 한다.
6. 창을 종료한 뒤 다음 실행에서 잔액·습득·장착이 유지되는지 확인한다. 추가 실행은 사용자 결과를 받은 뒤 진행한다. 같은 창에서 인벤토리 I·스킬트리 K·Esc 뒤 이동/조준/공격 복원, 사망/탈출 시 메뉴 정리도 함께 확인한다.
