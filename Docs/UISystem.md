# 미션 UI 첫 구현

`feature/UISystem`, 시작 기준 `origin/develop` = `6848b5e` (PR #5 병합).
2026-11-30 구현 시작, 2026-12-01 빌드·등록 연결 확인. 사용자 직접 플레이와 머지는 대기한다.

## 책임과 연결

```text
UWHealthComponent 현재/최대 체력 값 알림 ─┐
AWMissionGameState FWMissionStatus 알림 ─┼→ UWMissionUIBridge → 표시 값 → 등록 UMG
현재 Pawn·상호작용 후보/키 조회 ──────────┘                         │
AWMissionGameMode.TryReturnToStation ← UI 연결자 ← 복귀 요청 ───────┘
```

- 체력 원본은 `UWHealthComponent`, 미션 진행·결과 원본은 `AWMissionGameState`, 조건 판정·전환·이동은 기존 `AWMissionGameMode`가 소유한다. 상태 소유자는 화면 ID와 위젯 클래스를 모른다. 런타임 최대 체력 변경은 `SetMaxHealth`로 통지한다.
- `AWMissionLoopHUD`가 로컬 `UWMissionUIBridge`를 초기화한다. 연결자는 현재 Pawn의 체력·미션 스냅샷을 확보하고 해당 소유자의 타입이 정해진 알림을 구독한다. `Core` 컨트롤러와 게임플레이 입력에는 UI 의존성을 추가하지 않았다.
- 위젯은 `FWMissionHUDView`/`FWMissionResultView`만 읽는다. 캐릭터·체력 컴포넌트·GameMode·GameState 조회/캐스팅과 매 프레임 바인딩은 없다. 변경 알림을 `ApplySnapshot`/BP `OnSnapshotChanged`로 전달한다.
- 새 화면은 로드 완료 시 최신 값으로 시작한다. Pawn 교체에는 이전 체력 구독을 해제하고 새 스냅샷을 적용한다. GameState 교체·HUD/월드 종료에는 화면·구독·타이머·입력 모드·비동기 요청을 정리한다. 지연 콜백은 연결 수명·화면 요청 세대·현재 월드·현재 화면 조건을 재검증한다.
- 현재 상호작용 API는 거리·시야 기반 탐색이므로 연결자에서 0.1초마다 안내를 확인한다. 문구가 바뀔 때만 위젯을 갱신한다. 체력·진행·결과는 해당 소유자 알림을 사용한다.
- 결과 버튼은 값을 바꾸지 않고 연결자로 요청한다. 기존 `CanReturnToStation`으로 표시 가능 여부를 구하고, 실행은 `TryReturnToStation`이 다시 검증한다. 실패 복귀·이동 오류 재시도·성공의 선택 귀환 연출·자동 이동을 유지한다. 성공 결과를 보기 위한 새 대기 시간은 추가하지 않았다.

## 화면 등록과 클래스 교체

`Config/DefaultGame.ini`의 `[/Script/ProjectW.WUIScreenSettings] ScreenTable`이 `/Game/UI/Data/DT_UIScreens`를 가리킨다. 행 타입은 `FWUIScreenDefinition`이다.

| 안정적인 행 이름 / 화면 ID | Layer | WidgetClass 기본값 | 표시 계약 |
| --- | --- | --- | --- |
| `Mission.HUD` | HUD | `/Game/UI/Mission/WBP_MissionHUD.WBP_MissionHUD_C` | `UWMissionHUDWidget` |
| `Mission.Result` | Result | `/Game/UI/Mission/WBP_MissionResult.WBP_MissionResult_C` | `UWMissionResultWidget` |
| `Items.Inventory` | Menu | `/Game/UI/Inventory/WBP_Inventory.WBP_Inventory_C` | `UWInventoryWidget` (`CircleInventory` 추가) |

`ZOrder`는 레이어 내부 순서(0~100)이고 결과 레이어에는 100을 더한다. 체력·목표·탈출·결과 등 실행 상태는 테이블에 저장하지 않는다.

`CircleInventory`는 같은 테이블에 Menu 레이어(50~99)를 추가했다. HUD 수명의 `UWMenuHost`가 메뉴 생성·닫기·입력 포커스 복원을 담당하고, `UWInventoryUIBridge`가 Items의 값 스냅샷과 이동 요청을 연결한다. 다음 스킬트리 화면도 같은 호스트·등록 계약을 사용한다. 상세 구조·임시 규칙·검증은 [CircleInventory.md](CircleInventory.md)를 따른다.

1. 같은 표시 부모로 새 Widget Blueprint를 만든다. 기본 네이티브 배치를 사용하거나 디자이너 트리와 `OnSnapshotChanged`로 표현을 교체한다. 기본 배치는 디자인 교체용 초안이다.
2. 기본 텍스트 갱신을 사용하려면 HUD의 `HealthText`, `ObjectiveText`, `GuidanceText`, `InteractionText`를 TextBlock 변수로 연결한다. 결과는 `ResultText`, `DetailText`, `ReturnButton`(Button)이다. 모두 선택적 바인딩이다. 독자적인 결과 버튼은 상속한 `RequestReturn`을 호출한다.
3. PIE를 종료한 상태에서 `DT_UIScreens`의 해당 행 **WidgetClass만** 교체·저장한 뒤 새 미션에 진입한다. 예: `Mission.HUD` → `/Game/UI/Mission/WBP_MissionHUD_Compact.WBP_MissionHUD_Compact_C`. 화면 ID·레이어·게임플레이 코드는 바꾸지 않는다. 진행 중 화면의 에디터 핫 리로드는 이번 계약에 포함하지 않는다.
4. JSON은 최초 구성 예시다. 수동 편집 후 오래된 JSON으로 기존 테이블을 다시 채우지 않는다. `ConfigureUISystem.py`는 없는 UI 에셋만 만들고 기존 행·BP·게임플레이 콘텐츠를 덮어쓰지 않는다.

테이블 누락·행 누락·잘못된 행 타입·레이어·추상/다른 표시 계약 클래스·로드/뷰포트 연결 실패는 경고와 값 기반 최소 호환 표시로 처리한다. 로딩 중에도 탈출/상호작용 안내와 결과/R 복귀는 유지한다. 유효한 등록 화면을 만들면 해당 호환 표시는 사라진다.

소방서 정보·이전 결과·거점 상호작용, 화염/재 집계·물 스킬/쿨다운 진단은 **테스트용 임시 UI**로 남겼다. 화면 아래 진단과 새 UMG의 체력·목표·필수 안내·결과를 중복 표시하지 않는다. 화염 규칙·수치·입력·목표 정의·레벨 배치는 수정하지 않았다. 최신 화재 규칙은 `SkillFire.md`를 따른다.

## 확인 기록과 직접 플레이

- UE 5.8.3 Development Editor 빌드 통과. 최종 보정은 뷰포트 연결 오류 처리와 결과 포커스다. 로그: `Saved/Logs/UISystemEditorBuild.log`.
- 최초 UI 에셋 구성: 종료 코드 0, 요약 오류/경고 0. `Saved/Logs/UISystemConfigure.log`.
- 새 프로세스에서 저장된 BP 부모·Compact 기본값·화면 행을 재로딩하고, 메모리에서 `Mission.HUD.WidgetClass`만 바꿔 대체 계약이 연결됨을 확인했다. 원래 행을 복구하고 에셋은 저장하지 않는다. `Saved/Logs/UISystemReloadAudit.log`, `UISystemValidation.json`.
- 이 확인은 저장된 에셋·계약 검사다. 실제 위젯 생성·피해·사망·탈출·재출동의 플레이 성공을 뜻하지 않는다. 새 자동화 테스트·쿠킹·패키징은 실행하지 않았다.
- 2026-12-01 사용자 플레이의 읽기 로그에서 등록 HUD `WBP_MissionHUD_C` 생성(체력 100/100, 목표 0/4), 목표 1/4~4/4, 탈출 개방, `StationExit` 수락, 성공 결과와 소방서의 같은 시도 결과 소비를 확인했다. 시도 ID는 `70FE39EC4DF8F009A4BE379910E431EB`다. 에디터는 00:07:15 KST에 정상 종료됐다. 추가 플레이 창은 열지 않았다.
- 위 로그는 실제 HUD 생성과 성공 왕복 경로의 근거다. 화면의 시각적 갱신·체력 피해 표시·사망 결과의 버튼·재출동·교체 위젯의 실제 생성은 별도 사용자 확인 대기다. 이 로그로 해당 항목 통과를 주장하지 않는다. 기존 RecastNavMesh/UCrowdManager 경고와 종료 시 엔진 HTTP 요청 정리 경고가 있으며, UI 등록 오류는 기록되지 않았다.
- 기존 외부 `ProjectW 코드 구조 가이드.md`의 UI/미션 진입점, `ProjectW 기능 확장 가이드.md`의 UI 절·위치 표, `AGENTS.md`의 임시 UI 범위만 함께 갱신했다. 해당 문서는 저장소 상위 폴더에 있어 Git 변경에는 포함되지 않는다. 저장소에서 공유할 UI 사용법과 구조는 이 문서에 기록한다.

사용자가 같은 플레이 창에서 확인할 항목:

1. 소방서 패널·포탈 E → 미션 HUD 체력 100/100, 목표 0/4. 좌/우클릭 스킬·커서 조준·E 안내가 유지되는지 확인한다.
2. 피해 때 체력이 바뀌고 구조·적 처치 때 목표가 1/4~4/4로 갱신되는지 확인한다. 4/4에서 EXIT 안내와 탈출 상호작용이 유지돼야 한다.
3. 사망 실패 결과에서 복귀 버튼을 클릭해 소방서로 돌아간다. 재출동 시 이전 결과·체력·진행 표시가 남지 않아야 한다.
4. 성공 탈출 뒤 선택 귀환 연출/자동 이동을 보존하는지, 다시 출동하면 새 0/4와 체력으로 시작하는지 확인한다. 시퀀스가 없는 현재 콘텐츠에서는 성공 화면이 잠깐 보이거나 이동 전에 로드가 취소될 수 있다.

실제 사용자 확인 전에는 위 항목을 통과로 표시하지 않는다. 추가 플레이 실행·반복과 머지는 사용자 결과/승인을 기다린다.

최초 UISystem 범위에서는 CommonUI·MVVM 플러그인, Lyra 전체 구조, 범용 토픽 버스, 인벤토리·설정 화면을 추가하지 않았다. 강화석 인벤토리·공용 메뉴는 후속 CircleInventory 변경에서 추가했다.
