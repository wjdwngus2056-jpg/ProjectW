# 미션 UI 첫 구현

`feature/UISystem`, 시작 기준 `origin/develop` = `6848b5e` (PR #5 병합).
2026-11-30 구현 시작, 2026-12-01 빌드·등록 연결 확인. 사용자 직접 플레이와 머지는 대기한다.

## 에디터 중심 UI 제작 정책 — 2026-12-06

- 테스트용과 정식 UI 모두 Widget Blueprint의 Designer에서 패널·텍스트·버튼의 계층과 배치를 구성한다. 크기·여백·앵커·폰트·색·브러시·텍스처도 에디터에서 편집한다. 정적 제목·버튼·안내 문구는 위젯에 작성하고, 여러 화면이 공유하는 문구는 String Table을 사용할 수 있다.
- C++은 위젯 기반 클래스와 패널·텍스트·버튼의 연결 지점, 값 스냅샷, 사용자 요청을 제공한다. 디자이너가 만든 위젯에 직접 값을 적용할 때 `BindWidget` 또는 `BindWidgetOptional`을 사용하고, 화면마다 표현이 다른 값은 `OnSnapshotChanged`에서 받는다. 인벤토리 슬롯과 스킬 노드처럼 런타임에 반복되는 항목은 에디터에서 지정한 Widget Blueprint를 생성해 연결한다.
- 체력·목표 수·잠금 상태 같은 런타임 값과 DataTable의 표시 이름·설명은 기존 데이터 경로로 전달한다. 화면용 제목·라벨·안내 문장이나 배치를 검증하려고 C++에 문자열을 추가하거나 `DrawHUD`의 `DrawText`·`DrawRect`로 그리는 방식의 사용을 금지한다. 개발 진단은 `UE_LOG`를 사용한다.
- 교체 대상에는 `AWMissionLoopHUD`의 상단 거점 배너 및 호환 표시, 미션 HUD·결과와 인벤토리·서클·스킬트리의 네이티브 임시 레이아웃 및 문구가 포함된다. 필수 상호작용 안내와 결과·귀환 보기/요청 경로를 Widget Blueprint로 옮기고, 등록·로드 실패는 로그로 진단한다.
- 후속 제작은 UI에 들어갈 패널·프레임·게이지·아이콘 이미지 제작부터 시작한다. 개별 텍스처를 Unreal에 임포트해 Designer에서 이미지 브러시와 스타일로 지정하고, 디자이너에서 편집 가능한 텍스트와 값 표시를 연결한 뒤 `DT_UIScreens`에 등록한다. 테스트용 에셋의 용도는 에셋 설명과 작업 기록에 표시한다.

[Epic Widget Blueprint Designer](https://dev.epicgames.com/documentation/unreal-engine/widget-blueprints-in-umg-for-unreal-engine) · [Unreal Engine 5.8 위젯 바인딩](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/UMG/UMWidget_1?application_version=5.8)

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

1. 같은 표시 부모로 새 Widget Blueprint를 만들고 Designer에서 화면 계층과 배치를 작성한다. `OnSnapshotChanged`를 연결해 게임플레이 값이 바뀔 때 필요한 표시를 갱신한다.
2. 기존 부모에는 HUD의 `HealthText`, `ObjectiveText`, `GuidanceText`, `InteractionText`, 결과의 `ResultText`, `DetailText`, `ReturnButton`에 선택적 바인딩이 있다. 에디터 화면으로 전환할 때는 연결된 값과 표시 문구의 책임을 위 정책에 맞춘다. 결과 버튼은 상속한 `RequestReturn`을 호출한다.
3. PIE를 종료한 상태에서 `DT_UIScreens`의 해당 행 **WidgetClass만** 교체·저장한 뒤 새 미션에 진입한다. 예: `Mission.HUD` → `/Game/UI/Mission/WBP_MissionHUD_Compact.WBP_MissionHUD_Compact_C`. 화면 ID·레이어·게임플레이 코드는 바꾸지 않는다. 진행 중 화면의 에디터 핫 리로드는 이번 계약에 포함하지 않는다.
4. JSON은 최초 구성 예시다. 수동 편집 후 오래된 JSON으로 기존 테이블을 다시 채우지 않는다. `ConfigureUISystem.py`는 없는 UI 에셋만 만들고 기존 행·BP·게임플레이 콘텐츠를 덮어쓰지 않는다.

### 첫 구현의 호환 표시

첫 구현에서는 화면 등록·로드 실패나 로딩 중에 네이티브 호환 표시를 사용했다. 거점 정보·이전 결과·상호작용 안내와 화염·스킬 진단도 **테스트용 임시 UI**로 제공했다. 에디터 화면 제작과 함께 이 표시를 교체하고, 기존 탈출·상호작용 안내와 결과·복귀 요청이 이어지는지 확인한다.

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
