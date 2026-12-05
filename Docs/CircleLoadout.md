# 서클 장착·단축바·키 설정

`feature/CircleLoadout`, 기준 `origin/develop c3b0db4` (PR #9 병합). 작업 위치는 `W-Tree`이며 원본 프로젝트와 `W-Circle`의 콘텐츠는 수정하지 않는다.

## 사용 흐름

서클은 **강화 구성**, 단축바는 **사용할 장착 스킬**, 키 설정은 **단축바를 호출할 조작**을 결정한다. 세 ID를 같은 값이나 인덱스로 묶지 않는다. 초반 술법도 어느 해금 서클에든 장착할 수 있다.

- I/K는 기존 DataTable 등록과 `UWMenuHost`의 생성·포커스·닫기를 유지한다. 두 화면이 `UWCircleMenuWidget`의 같은 심장·동심원·스킬 자리·강화석 소켓·단축바 틀을 상속한다. 오른쪽만 보관함/스킬트리다.
- I에서는 강화석을 이동하고 K에서는 액티브를 서클 스킬 자리에 놓는다. 패시브는 습득 효과이며 끌지 않는다. 장착한 액티브는 별도 단축바에 끌어 배정한다.
- 서클 간 이동은 입력을 바꾸지 않는다. 이미 장착한 스킬을 찬 서클로 옮기면 서로 맞바꾼다. 미장착 스킬로 교체하면 밀려난 스킬의 단축바 참조는 `미장착`으로 남으며 실행하지 않는다. 처음 장착할 때 빈 단축바가 있으면 자동 등록한다.
- 단축바 간 배정도 서로 맞바꾼다. 키 버튼으로 조작을 변경한다. 검증용 기본 키는 좌/우클릭·Q·F이며 서클 번호와 무관하다. 이동·상호작용·I/K/R/Esc·콘솔·다른 단축바와의 중복은 거부한다. 보조 키 조합/패드는 후속 범위다.
- 드래그 시작 때 화면을 어둡게 하고 도메인이 미리 검증한 자리만 밝은 테두리와 표시 사본으로 강조한다. 사본은 히트 테스트를 받지 않는다. 실제 슬롯이 요청을 전달하고 도메인이 소유자/세대/습득/슬롯을 재검사한다. 취소·닫기·스냅샷 변경은 강조를 정리하며 원본을 이동하지 않는다.

## 책임과 수명

| 소유자 | 책임 |
| --- | --- |
| `Items/Data/FWCircleDefinition` | 서클 ID, 스킬 자리 ID, 초기 해금, 표시 순서. 키 필드 없음 |
| `FWHotbarDefinition` | 독립 단축바 ID, 기본 키, 표시 순서 |
| `AbilitySystem/Progression/FWCircleLoadoutRules` | 전체 정의/상태 검증, 이행 후보, 서클/단축바 배정 후보 |
| `UWPlayerProgression` | 재화·습득·서클/단축바 배정·AttemptId 영수증. 전체 후보 저장 성공 후 게시 |
| `UWSkillComponent` | Actor별 실제 인스턴스·서클 관계·실행 ID·쿨다운. 기존 AI 슬롯 API 유지 |
| `AbilitySystem/Input/UWHotbarInputComponent` | 단축바 입력 요청과 엔진 키 프로필. 놓기는 누를 때의 AbilityId/실행 ID로 전달 |
| `UWInventoryComponent` | 미션 한정 강화석 보유·소켓 장착. 현재 서클·태그·지원 기능으로 효과 계산 |
| UI 브리지/Presenter | 도메인 값 복사와 요청 전달. 위젯에 Actor/저장 원본을 전달하지 않음 |

`ApplyCircleLoadout`은 전체 구성을 검증한 뒤 적용한다. 이동한 인스턴스와 준비 중 실행을 유지하고 해제/교체한 스킬만 취소한다. ID별 쿨다운은 해제해도 남는다. 기존 규칙대로 강화량을 **활성화 시점**에 고정하므로 발사한 볼트에는 이동한 서클 효과를 소급하지 않는다. 기존 AI는 초기 장착 관계를 런타임 소유자에 이행하며 새 AI도 같은 서클 API를 쓸 수 있다.

강화석 배치 호환성은 기존 슬롯 타입/아이템 태그 규칙을 유지한다. 실제 효과에는 같은 서클·술법 태그·지원 기능이 모두 맞아야 한다. 응급처치·범위 술법이 수압 강화석으로 강화된다고 표시하지 않으며 경험치/정식 드롭 효과를 꾸미지 않는다.

## 저장 이행

진행 저장 스키마 1/2를 읽고 새 저장은 2로 쓴다. `LoadoutVersion=0`의 구형 기본/특수 배정을 첫 두 서클과 독립 단축바로 한 번 이행한다. 기존 선택을 우선하고 선택이 없던 기본 자리는 `InitialNodeId`로 기존 기본 제공 볼트/범위 술법을 보존한다. 해당 기본 제공 노드의 습득도 함께 기록한다. 이전에도 사용 가능했던 검증용 지급 구성을 명시한 것이며 최종 비용/구매 환불 정책을 확정하지 않는다. 재화·기존 습득·영수증을 보존한다.

이행도 기존 두 뱅크/CRC/읽기 확인을 거친 전체 후보 거래다. 저장 실패 시 런타임에 게시하지 않는다. 지원하지 않는 버전·잘못된 참조·중복 스킬·구형/신형 혼합 상태를 빈 저장으로 덮어쓰지 않는다. 키는 `EnhancedInputUserSettings`의 안정적인 매핑 이름으로 별도 저장한다. 엔진 기본 키 저장 API는 성공 여부를 반환하지 않으므로 영구 진행 저장의 검증/원자성 보장과 구분한다.

## 표준 사례 조사와 선택

- [Epic UMG Drag and Drop](https://dev.epicgames.com/documentation/en-us/unreal-engine/creating-drag-and-drop-ui-in-unreal-engine): 별도 `UDragDropOperation`과 시각 사본, 목표 `OnDrop`으로 표시와 승인을 분리한다.
- [Epic Widget Blueprints](https://dev.epicgames.com/documentation/en-us/unreal-engine/widget-blueprints-in-umg-for-unreal-engine): 같은 부모 위젯을 등록 화면들이 공유하고 내용만 조합한다. 별도 메뉴/포커스 체계를 만들지 않는다.
- [Epic Enhanced Input 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput?application_version=5.8), [MapPlayerKey](https://dev.epicgames.com/documentation/en-us/unreal-engine/BlueprintAPI/EnhancedInput/UserSettings/MapPlayerKey): 매핑 이름 기반 사용자 키 프로필을 채택한다. 로컬 UE **5.8.3**의 `InputAction.h`, `EnhancedActionKeyMapping.h`, `EnhancedInputUserSettings.h`, `EnhancedInputDeveloperSettings.h`와 대조했다. 작은 InputAction 자식이 보호된 설정을 초기화한다. 스킬 종류별 중앙 입력 분기는 만들지 않는다.
- [Epic FTableRowBase 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FTableRowBase?application_version=5.8), [SaveGame](https://dev.epicgames.com/documentation/unreal-engine/saving-and-loading-your-game-in-unreal-engine?lang=en-US): 기존 전체 참조/사이클 검증과 SaveGame 후보 확정을 유지하며 서클/단축바 참조도 저장 전에 검사한다.

## 검증과 남은 기획

빌드와 `ProjectW.SkillTree`의 기존 거래/서클 분리 검사를 실행한다. 새 검사는 저장 이행의 중복 방지, 서클 교체와 독립 단축바, 오래된 요청 거부, 미장착 참조, 스키마 2 왕복, 실제 근접 실행 중 이동·쿨다운 보존, 실제 물 볼트/미션 강화석의 이동 전후 가산을 확인한다. 사용자 저장 슬롯을 시험용으로 사용하지 않는다.

새 프로세스 에셋 검사는 두 등록 화면의 공통 부모, 실제 플레이어 컴포넌트, 서클/단축바 DataTable을 확인한다. 마우스 드래그의 명암·좌표·취소, 키 변경/재시작 복원, I/K 동일 표시, 미션 왕복은 사용자 플레이 확인이 남는다.

서클 두 개·단축바 네 칸·소켓/잠김·강화량은 검증용 샘플이다. 최종 수량·해금 정책·동일 술법의 복수 인스턴스는 후속 기획이다. 현재는 같은 AbilityId 인스턴스 하나를 허용하고 드래그는 복사가 아닌 이동이다. 화면은 독자적인 청록/황토/크림 배치와 비도트 선의 **테스트용 임시 UI**이며 정식 조선풍 아트/프레임으로 교체한다.

검증 결과: UE 5.8.3 Editor 빌드 통과. 기존 거래+초기 서클 검사 2/2, 강화석/저장 왕복을 보강한 최종 서클 검사 1/1 통과(검사 경고 0). 에셋 계약 검사 종료 코드 0, 오류/경고 0. 실제 물 볼트의 보정은 이동 전후 +25→0, 목적지 두 강화석 +50을 확인했다. 세부 결과는 [검증 기록](CircleLoadoutValidation.json)에 남긴다.

사용자 확인용 창 한 개를 실행했고 기존 진행 이행 완료·단축바 입력 4개 등록·거점 월드 시작 로그를 확인했다. 실제 마우스/키 조작과 재시작 확인은 사용자 피드백 대기다. [PR #10](https://github.com/wjdwngus2056-jpg/ProjectW/pull/10)은 Draft이며 머지하지 않았다.
