# 등급별 강화석과 공용 스탯

2026-12-10. 기준 develop `dc253c8`, 전용 브랜치 `feature/rune-definitions`. 상위 AGENTS.md, 코드 구조 가이드, 기획 6.1·6.4·7.1, 스킬 시스템 설계, 프로토타입 지침, CircleInventory와 CircleLoadout을 확인했다.

## 조사와 결정

- [Epic Data Driven Gameplay Elements, UE 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/data-driven-gameplay-elements-in-unreal-engine?application_version=5.8): 공통 FTableRowBase 행, 안정적인 행 ID, Soft 텍스처 참조, 에디터 편집 및 JSON import/export를 사용한다. 설치 엔진은 UE 5.8.3 CL 58210709이며 `Engine/Classes/Engine/DataTable.h`의 RowStruct/FindRow를 대조했다. 행 포인터는 조회 범위 밖에 보관하지 않고 Actor 시작 때 정의 값을 복사한다. 에디터 행 변경은 다음 플레이부터 읽는다.
- [Epic FGameplayTagQuery, UE 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/GameplayTags/FGameplayTagQuery?application_version=5.8): 같은 써클 후보에 TargetQuery.Matches를 적용한다. 설치 `GameplayTags/Classes/GameplayTagContainer.h`의 IsEmpty/Matches/MakeQuery_MatchAllTags와 대조했다. All/Any/None 조건은 엔진 쿼리 편집기를 사용하고 자체 태그 문자열 파서를 만들지 않는다. 빈 쿼리는 실수로 모든 술법을 강화하지 않도록 정의 오류다.
- 기존 인벤토리의 Actor별 보유 GUID/장착 GUID, 슬롯 타입·태그 호환성, 미션 AttemptId/Revision 검증은 유지한다. GAS/Data Registry/전역 런타임 소유자를 추가할 규모가 아니므로 작은 값 카탈로그를 사용한다. 일반 아이템과 네 등급 테이블의 ID 충돌은 전체 로드를 거부한다.
- 기존 수신점: 수뢰탄(Bolt)은 발사한 한 발의 진압량을 AWBoltProjectile에 복사하고, 진압포(WaterBlast)는 초당 진압량에 접촉 시간을 곱한다. 같은 Suppression 스탯이 각 단위를 따른다. 쿨다운은 UWAbility의 활성화 계산/커밋 확정, Healing은 응급처치의 실제 TryRestoreHealth에만 연결한다. 태그만으로 지원 기능을 선언하지 않고 자식의 GetSupportedStats가 실제 수신점을 제공한다.

## 정의와 수명

`Content/Items/Data/DT_Runes_{Common,Rare,Epic,Legendary}` 네 에셋은 모두 `FWRuneDefinition`이다. ID는 행 이름, 등급은 WItemSettings의 테이블 위치다. 표시 이름·설명·Soft 아이콘·TargetQuery·Modifiers를 한 행에 편집한다. 새 강화석에 코드 등록이 필요 없다. 새 스탯은 enum과 실제 수신점 및 GetSupportedStats를 먼저 연결해야 한다.

`FWItemCatalog`는 네 테이블과 일반 DT_Items를 같은 조회로 제공한다. 기존 `Rune.WaterPressure` ID를 Common으로 이행하고 DT_Items에는 일반 장비 정의를 보존한다. 구형 SuppressionBonus/RequiredAbilityTags/RequiredFeature도 카탈로그에서 같은 스탯으로 변환한다. GetSuppressionBonus는 이전 검사 호환 API이며 실제 실행은 기본값을 포함해 공용 계산한다.

공식: `(기본값 + 가산 합계) × max(0, 1 + 비율 합계)`. 비율 0.5는 +50%, -0.2는 -20%다. 가산/비율 순서는 행·장착 순서와 무관하다. 이전 검증용 진압 가산 ±100 상한을 유지하며 최종 안전 범위는 0~1,000,000이다. 이는 정식 중첩 밸런스 확정이 아니다. 대상 술법이 보정 목록의 모든 스탯을 지원해야 강화석 전체를 적용한다.

미션 강화석은 Inventory의 BeginMission/EndMission에서 지급·정리한다. 실행의 보정 목록은 활성화 때 복사하고 종료 때 비운다. 써클 이동·강화석 교체는 진행 중 준비/채널과 비행 중 투사체에 소급하지 않는다. 영구 FirstAidBonus/물길 등은 기존 LearnedSkills/PlayerProgression 소유자에서 유지하고 미션 정리가 지우지 않는다. 물길 집중은 기존처럼 실행 시작에 패시브를 복사하고 접촉하는 동안 누적한다.

아이템 항목은 기존 UWItemSlotWidget 계약을 사용하는 WBP_ItemSlot Designer 에셋에서 이름·등급·아이콘을 표시한다. 보관칸·써클·드래그 사본은 같은 항목 클래스를 사용한다. 정적 빈 칸/잠김 문구와 배치·글꼴은 Designer가 소유한다. 아이콘과 수치는 **테스트용 임시 UI/밸런스**다. 선택 보상·정식 드롭·엘리트 오브젝트·경험치는 후속 브랜치다.

## 행 추가와 원본 관리

1. 등급에 맞는 DT_Runes를 열고 전역에서 고유한 행 이름(ID)을 추가한다. 이름·설명·아이콘, 대상 쿼리, 스탯/연산/값 목록을 입력하고 저장한다. 등급을 행에 중복 입력하지 않는다.
2. 대상 술법의 태그와 GetSupportedStats를 확인한다. 현재 Suppression은 수뢰탄과 진압포, Healing은 응급처치, CooldownSeconds는 공통 부모가 받는다. 진압포의 초당값은 접촉 시간에 곱하고, 응급처치는 영구 추가 회복량을 기본값에 더한 다음 강화석 보정을 계산한다.
3. 다음 플레이에서 저장된 테이블을 읽는다. 코드 분기/등록은 필요 없다. 검증 지급이 필요할 때만 DefaultGame.ini의 DevelopmentMissionGrants에 그 ID를 지정한다. 정식 획득 API도 TryGrantItem을 쓴다.
4. 커밋 전 에디터 Python에서 `Scripts/RuneDefinitions/SyncSources.py`를 실행해 저장한 행을 추적 JSON으로 내보낸다. DataTable 자체의 Export JSON을 같은 경로에 저장해도 된다. 에셋은 해당 JSON을 Reimport 원본으로 기억한다. 에셋과 JSON을 함께 커밋하고 `Inspect.py`로 값과 원본 재임포트 왕복을 검사한다.

`Configure.py`는 최초 구성/구형 ID 이행용이며 이미 있는 강화석 행을 덮어쓰지 않는다. 일반적인 행 편집 뒤에는 SyncSources만 쓴다. 임시 아이콘은 프로젝트에서 직접 작성한 기하 원본이며 `CreateIconSources.py`로 재현한다. 외부 임포트 묶음이나 정식 아트가 아니다.

## 검증

- UE 5.8.3 `ProjectWEditor Win64 Development` 최종 빌드 성공. `Saved/Logs/RuneDefinitionsBuild.log`.
- 최초 구성 종료 코드 0, 오류/경고 0. 별도 프로세스의 저장 에셋/추적 JSON 대조와 임시 테이블 재임포트 왕복도 종료 코드 0, 오류/경고 0. `RuneDefinitionsConfigure.log`, `RuneDefinitionsAssetAudit.log`와 [저장본 기록](AssetAudit.json).
- 집중 검사 `ProjectW.Runes.DefinitionsAndExecution` 최종 1/1 통과, 경고 0. 실제 수뢰탄 명중 진압량 50, 준비 중 제거 후 명중도 50, 진압포 초당 60→90 및 실행 중 제거 후 유지, 실제 응급처치 25→37.5와 커밋 쿨다운 8→6초를 확인했다. 실제 저장 WBP를 생성해 이름·등급·아이콘 값 바인딩과 빈 칸 브러시 제거도 검사했다.
- 같은 검사에서 기존 미션 지급(반복 시작 중복 없음), 써클·태그·모든 스탯 지원 조건, 중복 ID 거부, 일반 무기 슬롯 호환성과 Owner 수명, 미션 아이템·장착 관계 정리와 다음 시도 새 지급을 확인했다. 사용자 진행 저장은 수정하지 않는다.
- 기존 `ProjectW.SkillTree.CircleLoadout`, `ProjectW.SkillTree.Transactions` 회귀 검사 2/2 통과. 기존 수압 +25→0/+50 써클 이동, 영구 습득·패시브 수치·저장 거래를 유지한다. `Saved/Logs/RuneDefinitionsTests.log`.
- 준비 검사 추가 때 0.2초 준비와 실제 비행 약 0.45초를 합친 시간보다 짧게 기다려 실패한 것을 확인했다. 대기를 0.8초로 고쳐 뒤 채널 검사에 투사체가 섞이지 않도록 한 뒤 집중 검사 통과. 게임플레이의 명중 경계는 변경하지 않았다.
- `WMissionGameMode`의 실제 결과 확정은 Inventory.EndMission 뒤 StopMissionGameplay의 실행 취소/월드 투사체 제거를 유지한다. 자동 검사는 임시 월드의 지급·장착·진압 수신점·인벤토리 정리까지이며, 실제 한 판의 탈출/귀환과 마우스 조작은 사용자 확인 대기다. 쿠킹/패키징은 수행하지 않았다.

상세 결과: [Validation.json](Validation.json).


## 사용자 플레이 순서

거점 플레이 창 하나에서 K로 수뢰탄과 진압포를 서로 다른 써클에 장착하고 단축바에 배정한다(진압포가 미습득이면 기존 화재진압 계열 구매 규칙을 따른다). 미션에 출동한 뒤 I에서 수압(일반)을 수뢰탄 써클에, 분사(희귀)를 진압포 써클에 넣는다. 서로 바꾸거나 다른 써클로 옮기면 해당 효과가 사라져야 한다. 실행 중 변경은 다음 실행부터 반영된다. 성공 탈출/실패 후 다음 출동에서는 이전 장착이 사라지고 보관함에 새 샘플 둘이 지급되어야 한다. 아이템 툴팁은 행 설명을 그대로 표시한다.

사용자용 플레이 창 **하나**를 실행했다(PID 11456, 1440×900 창 모드). 응답하는 실제 창 핸들과 거점 월드 시작, 정의 카탈로그 5개 로드, 단축바 입력 4개 및 기존 진행 준비 로그를 확인했다. 창에서 자동 조작/추가 플레이 검증을 수행하지 않았으며 사용자 결과를 기다린다. `Saved/Logs/RuneDefinitionsUserPlay.log`.
