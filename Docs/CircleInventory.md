# 강화석 인벤토리·써클 장착

> 후속 구현: 공통 심장·서클 화면과 실제 장착 관계 연동은 [CircleLoadout](CircleLoadout.md)을 따른다. 아래 고정 AbilityIds 설명은 이전 구현 이력이다.

`feature/CircleInventory` 전용 worktree `W-Circle`, 기준 `029b064` (PR #7 포함). 싱글플레이, 자체 술법 시스템, 미션 한정 강화석의 수직 경로다. 스킬트리·장기 재화·저장·네트워크는 이 변경 범위 밖이다.

> 후속 기획 확인(2026-12-05, SkillTree 작업): 현재 구현은 유지한다. 다음 작업에서 I와 K 화면의 왼쪽에 같은 심장·서클 장착 패널을 공유하고, 실제 서클에 장착한 스킬을 같은 서클의 강화석으로 강화하도록 연결한다. 오른쪽만 인벤토리/강화석과 스킬트리로 바뀐다. 현재 정의의 고정 AbilityIds와 별도 기본/특수 슬롯 화면을 최종 서클 장착으로 간주하지 않는다. 자세한 기준은 [SkillTree의 다음 작업 기준](SkillTree.md#다음-작업-기준--공통-심장서클-ui)을 따른다. 이번 기록은 W-Tree의 문서 변경이며 W-Circle의 코드·에셋을 수정하지 않는다.

## 표준 사례 조사와 선택

- [Epic UMG 드래그 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/creating-drag-and-drop-ui-in-unreal-engine): `DetectDragIfPressed` → 별도 `UDragDropOperation`과 시각 → 대상 `OnDrop` 흐름을 사용한다. 원래 슬롯을 드래그 시작 때 비우지 않으므로 취소/범위 밖 드롭이 상태를 바꾸지 않는다.
- [Epic UUserWidget::OnDrop](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/UMG/UUserWidget/OnDrop): 웹 API 본문은 도구에서 표시되지 않아 **로컬 UE 5.8** `Runtime/UMG/Public/Blueprint/UserWidget.h:789`와 `Private/UserWidget.cpp`의 `NativeOnDrop`을 확인했다. 드롭은 처리 여부와 관계없이 드래그를 끝내며 반환값은 이벤트 처리 여부다. 게임플레이 승인은 Items에서 별도로 확정한다.
- [Epic Lyra Inventory and Equipment](https://dev.epicgames.com/documentation/unreal-engine/lyra-inventory-and-equipment-in-unreal-engine): 정의·보유 개체·장착 개체의 수명을 분리하는 원칙을 적용했다. 공개 문서는 5.9로 표시되므로 Lyra의 전체 API/플러그인/GAS/복제나 Controller-Pawn 분리를 복사하지 않는다. ProjectW는 Actor 조합 컴포넌트와 DataTable, 자체 Ability를 유지한다.

## 구조·상태 소유권

요청자는 로컬 UMG와 향후 AI/획득 경로, 승인자는 `Items/Inventory/UWInventoryComponent`다. 상태 소유자는 각 Actor의 컴포넌트이며 GameInstance나 위젯에 보유 상태를 두지 않는다.

| 식별자 | 의미·수명 |
| --- | --- |
| Item DataTable 행 이름 | 안정적인 콘텐츠 정의 ID, 동일 정의로 여러 개체 생성 가능 |
| OwnerId | 컴포넌트 개체의 소유자 식별, 다른 Actor의 payload 거부 |
| ItemId | 실제 보유 개체 GUID, 장착/해제 후에도 유지 |
| EquipmentId | 장착 중 관계 GUID, 해제 시 제거·다른 소켓으로 이동 시 새로 발급 |
| SlotId | 안정적인 보관칸/호환 장비 슬롯/소켓 위치 ID |
| CircleId | 술법 정의 ID와 소켓을 연결, 화면 위치·입력 슬롯과 구분 |
| AttemptId·Revision | 현재 미션과 보유 상태 세대, 오래된/중복 드래그 거부 |

`Items/Data`는 아이템의 표시 정보·수명·태그·호환 슬롯 타입·술법 조건과 초기 슬롯/써클 정의다. 런타임 `Items/Inventory`는 보유 개체, 현재 위치, 장착 개체, 잠금과 써클 해금 집합을 소유한다. 초기 해금 값은 작은 테스트 구성이다. 영구 해금/저장 구현을 뜻하지 않으며 미션 종료 때 써클 집합을 지우지 않는다.

`TryMoveItem`은 현재 소유자/미션/리비전, 실제 보유·출발 위치, 소켓 잠금·타입·필수 아이템 태그, 빈 대상 여부를 모두 검사한 뒤 원자적으로 위치와 장착 관계를 바꾼다. 거부 때 리비전도 바뀌지 않는다. UI의 드래그 시작/취소에는 상태 변경 API가 없다. 같은 payload 재사용은 성공 후 리비전 불일치로 거부한다. 보유 ID가 같아도 장착 ID는 별개다.

무기·장비도 DataTable의 호환 슬롯 타입·아이템 태그·`Owner`/`Mission` 수명을 사용해 같은 payload/슬롯 위젯/이동 API를 쓴다. `Owner`는 **현재 Actor 수명**이며 영구 저장 의미가 아니다. 장착 중 Actor/능력 부여가 필요한 후속 장비는 장착 관계의 생성/종료에 그 도메인 수명을 연결한다. 인벤토리 UI에 아이템 종류별 분기는 추가하지 않는다. `Development.WeaponContract`는 미지급 계약 예시로, 무기 게임플레이 완성을 뜻하지 않는다.

`Mission/Framework/AWMissionGameMode`가 플레이 개방 때 `BeginMission`, 결과 확정 때 `EndMission`을 모든 조합 인벤토리에 요청한다. 소유자 종료에도 정리한다. 미션 개체·장착 관계를 제거하고 다음 술법의 보정 후보가 사라진다. 기존 미션 종료 경로는 실행 중 Ability를 취소하고 발사된 투사체도 제거한다.

## 임시 기획·콘텐츠 범위

- 엘리트 강화석 획득 경로는 현재 없다. `WItemSettings.DevelopmentMissionGrants`에 명시한 **개발용 샘플 강화석 두 개**를 실제 미션 플레이 개방 시 플레이어에게 한 번 지급하고 `LogWItems`에 기록한다. 재출동은 새 시도·새 개체다. 드롭 확률/테이블 밸런스는 확정하지 않는다.
- 테스트 정의는 보관칸 6개, 써클 2개, 안쪽 소켓 2개/바깥 소켓 3개(하나 잠김), 별도 무기 호환 슬롯 하나다. 써클은 모두 초기 해금이다. 슬롯 수·해금 수명과 조건은 최종 기획이 아니다.
- **찬 대상은 거부한다.** 먼저 빈 보관칸으로 장착 해제한 다음 장착한다. 자동 교환/자동 반환/삭제는 하지 않는다. 빈 소켓 간 이동, 빈 보관칸 간 이동도 같은 요청이다.
- 예시 강화석은 물+투사체 태그와 실제 `Skill.Feature.Suppression` 지원 기능을 모두 요구한다. `Circle.1`의 `Test_Bolt`만 해당하며 `Circle.2`로 옮기면 물 볼트에는 적용되지 않는다. 범위 술법은 지원 기능/태그 조건도 다르다.
- 진압량 +25, 같은 효과는 가산하고 합계 +100 상한이다. **임시 검증 수치**이며 최종 중첩 정책이 아니다. 활성화 때 이번 실행의 보정을 복사한다. 진행 중 실행과 이미 발사된 투사체에는 장착 변경을 소급 적용하지 않는다. 기존 쿨다운과 클래스 기본값을 변경하지 않는다.
- 메뉴를 열어도 미션은 계속 진행한다. 입력 포커스만 메뉴로 옮기고 플레이어 이동·커서 회전을 잠근다. 결과가 발생하면 메뉴를 닫고 기존 결과 화면으로 연결한다.

## 공용 메뉴 계약 — 다음 스킬트리 화면

기존 `WUIScreenSettings.ScreenTable`과 `DT_UIScreens`를 그대로 사용한다. `EWUIScreenLayer::Menu`를 기존 enum 뒤에 추가했고 기존 HUD/Result 값은 유지한다. `UI/Screens/UWMenuHost`는 로컬 HUD 소유의 컴포넌트로 한 메뉴만 로드/표시/닫는다. 새 전역 UI Subsystem은 없다.

1. `UWMenuWidget` 파생 UMG BP를 만들고 화면 테이블에 안정적인 ID, `Menu` 레이어, Soft 위젯 클래스와 ZOrder(0~49)를 등록한다. 메뉴는 50~99, 기존 결과는 100 이상이다.
2. 스킬트리 도메인 연결자를 HUD 수명에 조합한다. `OpenMenu(ScreenId, ExpectedContract)` 후 `OnOpened`에서 현재 스냅샷을 전달하고, 도메인의 실제 변경 알림으로만 갱신한다. 위젯은 값 스냅샷과 요청만 사용한다.
3. `RequestClose`/Esc/I로 닫는다. 공용 호스트가 세대를 증가시키고 드래그·비동기 로드·화면을 정리하며 자신이 추가한 입력 무시 횟수, 커서와 기존 포커스를 복원한다. 이 로컬 HUD의 기본 복귀 입력 모드는 GameOnly다. 결과 포커스는 미션 연결자가 메뉴 정리 뒤 설정한다.
4. Pawn/월드/HUD 교체에서는 연결자의 구독과 메뉴를 종료한다. 로드 실패·잘못된 계약은 로그를 남기고 닫아 플레이 입력을 유지한다. 로드 중 닫기 후 늦은 콜백은 세대·월드·로컬 소유자를 확인해 화면을 되살리지 못한다.

인벤토리의 `Items.Inventory` 행은 `WBP_Inventory` → `UWInventoryWidget` 계약이다. 기본 UMG는 **테스트용 임시 UI**이며 심장 주변 동심원·소켓, 보관칸, 잠금/거부 안내와 닫기 버튼을 검증한다. 정식 디자인은 같은 표시 부모와 `OnSnapshotChanged`/`RequestMove`를 사용해 교체한다. 슬롯은 `FWItemSlotView`, payload는 `FWItemMoveRequest`, 드롭은 대상 슬롯 ID만 추가한다. 화면은 강화석/무기 종류를 검사하지 않는다.

## 검증·직접 플레이

- UE **5.8.3** `ProjectWEditor Win64 Development` 최종 빌드 통과. `Saved/Logs/CircleInventoryEditorBuild.log`.
- 최초 정의·UMG 구성 종료 코드 0, 요약 오류/경고 0건. `Saved/Logs/CircleInventoryConfigure.log`.
- 별도 프로세스의 저장 에셋 검사 종료 코드 0, 요약 오류/경고 0건. 아이템 정의 2개, 슬롯 12개, 써클 2개, 기존 HUD/결과 및 새 메뉴 행, 실제 플레이어 인벤토리 컴포넌트, Bolt/범위 술법 ID·태그·지원 기능을 확인했다. `Saved/Logs/CircleInventoryAssetAudit.log`, `Saved/CircleInventoryAssetAudit.json`.
- 첫 플레이어 참조 검사에서 worktree에 없는 Git 제외 `Content/Assets`로 스켈레톤/애니메이션 오류가 발생했다. 원본 프로젝트에서 23개 로컬 콘텐츠(약 32MB)를 **읽기·복사만** 하여 worktree에 준비한 후 같은 검사를 통과했다. 원본과 다른 브랜치는 수정하지 않았고 로컬 콘텐츠 사본은 기존 Git 제외 규칙을 유지한다. 새 checkout에서도 같은 개발 콘텐츠가 필요하다.
- `git diff --check` 통과. 실제 드래그/해제·입력 복원·성공/실패 왕복은 사용자 직접 확인 대기다. 새 자동화 게임 테스트·쿠킹·패키징은 수행하지 않았다. 실제 UI 생성·보정 적용 성공을 에셋 검사만으로 주장하지 않는다.

사용자용 플레이 창 하나에서 확인한다:

1. 소방군 거점에서 E로 출동하고 `[I]`를 누른다. 개발용 강화석 두 개와 심장·동심원 써클이 보여야 한다.
2. 보관칸 → 1써클 빈 소켓 → 다른 빈 소켓 → 빈 보관칸 순으로 드래그한다. 잠긴 소켓·무기 슬롯·찬 소켓·빈 화면에 놓거나 취소하면 보유/장착이 바뀌지 않아야 한다.
3. 1써클에 장착한 상태로 닫고 물 볼트의 진압을 확인한다. 2써클로 옮기면 물 볼트 보정이 사라진다. 두 개를 1써클에 넣으면 +50이다. 로그 `LogWSkills Verbose`의 Base/Bonus/Final 값을 함께 볼 수 있다.
4. I/Esc/닫기 버튼 후 이동·조준·공격·E가 돌아오는지 확인한다. 성공 탈출 또는 실패 후 다음 출동에서 이전 강화석 ID·장착 효과가 남지 않고 새 샘플로 시작해야 한다.

`Scripts/ConfigureCircleInventory.py`는 최초 없는 에셋/등록 행만 만든다. 기존 화면 행·미션 콘텐츠는 보존한다. JSON은 초기 구성 출처이며 수동 변경 뒤 자동 재임포트하지 않는다. `Scripts/InspectCircleInventory.py`는 새 프로세스에서 저장된 부모·행·태그·술법 연결을 검사한다.
