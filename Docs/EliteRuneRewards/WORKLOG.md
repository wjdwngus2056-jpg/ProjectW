# 엘리트 강화석 선택 보상

2026-12-10. `develop` 854fd0b에서 시작한 `feature/elite-rune-rewards`. 상위 AGENTS.md, 코드 구조 가이드, 스킬 시스템 설계, 게임 기획 6.1·6.4·7.1, 프로토타입 지침과 `Docs/RuneDefinitions/WORKLOG.md`를 확인했다. 현재 싱글플레이와 기존 미션 성공·써클·스킬 실행 경계를 유지한다.

## 공식 사례 대조와 선택

- [Epic Random Streams](https://dev.epicgames.com/documentation/en-us/unreal-engine/random-streams-in-unreal-engine), [UE 5.8 FRandomStream](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Core/FRandomStream/__ctor?application_version=5.8): 시드로 반복 가능한 스트림을 만들고 설치 UE 5.8.3 CL 58210709의 `Math/RandomStream.h`에서 `GetFraction`의 [0,1) 범위를 대조했다. 웹의 개요 기본 페이지는 5.9로 갱신돼 있어 버전 지정 API와 설치 소스를 함께 확인했다. 전역 RNG나 하위 비트 나머지 연산을 쓰지 않는다. ID를 정렬하고 같은 시드·정의에는 같은 순서를 얻는다. 재개할 때 시드로 다시 추첨하는 대신 확정 후보 자체를 월드 오브젝트에 보관한다.
- [UE 5.8 Data Driven Gameplay Elements](https://dev.epicgames.com/documentation/en-us/unreal-engine/data-driven-gameplay-elements-in-unreal-engine?application_version=5.8): `FTableRowBase`, 안정적인 행 ID, 에디터 편집·JSON 원본을 사용한다. `DataTable.h`의 RowStruct/FindRow와 기존 FWItemCatalog를 대조했다. `FDataTableRowHandle`은 출처 프로필을 참조하며 추첨 때 값을 복사한다. 강화석 이름·아이콘·설명·태그·보정을 드랍 표에 복제하지 않는다.
- [UE 5.8 Metadata Specifiers](https://dev.epicgames.com/documentation/en-us/unreal-engine/metadata-specifiers-in-unreal-engine?application_version=5.8): 기존 `IWInteractable`의 C++ 전용 계약을 유지한다. 플레이어의 300cm 후보 탐색을 재사용하고 실제 열기/지급 요청에서 시도·현재 Pawn·생존·거리·시야를 다시 검사한다. 실험적 InteractionInterface 플러그인을 추가하지 않는다.
- [UE 5.8 ProjectPointToNavigation](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/NavigationSystem/UNavigationSystemV1/ProjectPointToNavigation?application_version=5.8), [UNavigationSystemV1](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/NavigationSystem/UNavigationSystemV1?application_version=5.8): 설치 NavigationSystem.h/NavigationPath.h와 대조했다. 시체 주변 후보를 NavMesh에 투영한 뒤 플레이어에서 완전한 경로가 있는 위치를 사용한다. 마지막 대체 지점은 플레이어 주변이며, 유효 위치가 전혀 없으면 오류를 기록한다.
- [UE 5.8 Creating Widget Templates](https://dev.epicgames.com/documentation/en-us/unreal-engine/creating-umg-widget-templates-in-unreal-engine?application_version=5.8), [UMG Styling](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-styling-in-unreal-engine?application_version=5.8): 기존 UWMenuHost·DT_UIScreens·스냅샷/요청 분리를 유지한다. 설치 EditorUtilityLibrary.h/cpp의 AddSourceWidget은 Designer 트리 저장과 변수 GUID 등록을 함께 수행한다. 최초 구성은 에디터 Python으로 저장하고, 런타임 C++은 Designer 연결점에 값만 전달한다. C++ DrawText/DrawRect/WidgetTree 레이아웃을 추가하지 않는다.

## 소유권과 지급

- `Actors/Components/UWEliteRuneRewardComponent`: AI 계열에 조합하며 `bElite=false`가 기본이다. `bElite`와 유효한 프로필을 명시한 대상의 최초 실제 사망만 보상을 생성한다. 일반 적의 공격·목표 보고와 분리한다.
- `Items/Rewards/FWRuneDropProfile`: 출처별 등급 확률, 강화석 ID·가중치, 후보 수(3~5), 보상 BP 참조다. 추첨은 후보마다 남아 있는 유효 등급의 확률을 재정규화하고 해당 등급의 ID 가중치로 고른 뒤 ID를 제거한다. 빈 등급·누락/일반 장비 ID·비양수/비유한 가중치를 제외한다. 중복 ID/등급 항목은 가중치를 합친다. 극단값 합계 오버플로를 줄이기 위해 최댓값으로 먼저 정규화한다. 0 확률은 제외이며, 유효 ID가 부족하면 가능한 개수만 제시한다. 빈 풀은 가짜 후보를 만들지 않는다.
- `Actors/WorldObjects/AWRuneRewardPickup`: 시도 ID·보상 GUID·고정 후보·소진 상태를 소유한다. 빛나는 몸체와 조명은 BP·재질에서 편집한다. 후보는 생성 때 한 번 확정된다. 화면 닫기·다시 열기는 이 값을 바꾸지 않는다.
- `Items/Rewards/UWRuneRewardSession`: Pawn의 현재 선택 요청 연결만 보관한다. `UI/Rewards` 연결자가 HUD 수명의 공용 메뉴로 표시한다. 위젯은 ID를 요청하며 후보/보유 상태를 결정하지 않는다.
- 지급은 현재 세션·보상 GUID·후보 포함 여부와 미션 상태를 재검사하고 기존 `TryGrantItem` 한 번만 호출한다. 지급 알림 중 재진입은 잠그며 성공 후만 소진한다. 인벤토리 부족이면 오브젝트와 후보를 그대로 유지하고 Designer 안내를 표시한다. 닫고 I에서 보관칸을 비운 뒤 다시 받을 수 있다.
- 미션 결과/월드 종료는 미수령 오브젝트·열린 선택 세션을 정리한다. 기존 Inventory.EndMission이 수령 강화석·장착 효과를 지우며, 이전 선택 요청은 다시 지급할 수 없다. 영구 진행 소유자나 네트워크 기능은 추가하지 않는다.

## 에디터 편집

| 에셋 | 편집할 내용 |
| --- | --- |
| `/Game/Items/Data/DT_RuneDrops` | 출처 행, CandidateCount 3~5, RarityChances, Entries의 RuneId/Weight, PickupClass |
| `/Game/Items/Data/DT_Runes_{Common,Rare,Epic,Legendary}` | 기존 실제 강화석 정의. 등급은 등록 테이블에서 얻음 |
| `/Game/UI/Rewards/WBP_RuneReward` | 화면 배치·정적 안내·닫기·부족 안내, CardClass |
| `/Game/UI/Rewards/WBP_RuneRewardCard` | 아이콘·이름·등급·효과·태그 조건·호환 술법·선택 버튼의 Designer 배치/스타일 |
| `/Game/Items/Rewards/BP_EliteRuneReward`, `M_EliteRewardGlow` | 보상 지점 메시·빛·재질·상호작용 안내 |
| `/Game/UI/Data/ST_Enhancement` | 현재 써클 장착·미장착·미습득 등 공용 동적 표시 서식 |

화면과 아이콘·등급 색/확률/가중치는 **테스트용 임시 UI/표현·검증용 수치**다. 프로필 `Elite.Validation`의 초기 상대 확률은 일반60/희귀25/영웅12/전설3, 네 기존 ID의 가중치는 각각100, 후보 수는3이다. 개별 등급에 정의가 하나씩이므로 같은 보상에서 먼저 소진된 등급은 다음 후보에서 제외된다. 이 값은 최종 밸런스가 아니다.

카드는 기존 정의의 이름·아이콘·등급과 효과 수치를 보여주며, 태그 쿼리의 All/Any/None 구조를 한글로 표시한다. 술법 정의의 실제 태그와 모든 지원 스탯을 확인한 적용 가능 술법만 나열한다. 현재 장착 써클/미장착/미습득을 구분한다. 실행과 미리보기의 지원 조건은 `FWResolvedItemDefinition::Supports`를 공유한다. 선택은 장착이 아니며 같은 써클에 넣어야 적용된다는 안내를 화면에 둔다. 전체 인벤토리 UI 개편은 포함하지 않는다.

최초 구성: 에디터 Python `Scripts/EliteRuneRewards/Configure.py`. 이미 저장된 두 WBP의 Designer는 덮어쓰지 않는다. 평소 프로필 편집 뒤에는 `SyncSources.py`로 저장 에셋의 JSON 원본을 갱신한다. 기존 강화석/문구는 RuneDefinitions의 SyncSources 절차를 따른다. `Inspect.py`는 별도 프로세스에서 원본 재임포트 왕복·바인딩·명시적 엘리트 설정을 검사한다.

## 검증 사례

첫 출동 `Mission_FirstCourtyard`의 기존 `First_Threat01` 한 개에만 엘리트와 `Elite.Validation` 프로필, 재현용 RewardSeed=2701을 지정했다. 다른 두 일반 적과 구조·세 지정 적의 네 필수 목표, `First_EntryExit` 탈출 지점은 유지한다. 첫 미션만 `bGrantDevelopmentItems=false`로 설정하여 기존 무료 샘플 대신 실제 획득한 강화석을 사용한다. 이전 테스트 미션의 샘플 지급은 유지한다.

집중 검사 `ProjectW.Runes.EliteRewardFlow`는 별도 `-UserDir=.../Saved/EliteRewardValidation`에서 실행한다. 시드 반복·3~5개·풀 축소/중복/가중치, 실제 첫 미션 처치와 E 상호작용, 저장 Designer 버튼, 닫기/재열기, 보관함 부족·잘못된/중복 요청, 기존 써클 이동, 같은 미션 후속 실제 볼트 명중, 일반 적·필수 목표·성공 탈출과 미수령 보상 정리를 한 흐름으로 확인한다. 수치 확인용 화염 컴포넌트와 종료 직전 미수령 보상은 검사 프로세스에만 만든다. 사용자 수동 플레이 통과와는 구분한다.

빌드에서 새 파일 배치로 기존 두 UI `.cpp`의 익명 네임스페이스 `Place`가 같은 unity 파일에 들어가 충돌했다. 에디터 보조 함수만 `PlaceDesignerWidget`으로 구분했다. 최초 에디터 Python 구성의 TextBlock API는 `justification` 속성으로 맞췄다. 검증 맵 저장에 사용한 구형 NavMesh 크기4200×2800을 최신 LayoutRules의8400×6000으로 바로잡았다. 검사 중 중복 항목을 추가할 때 컨테이너 내부 참조를 직접 Add한 오류는 값 복사로 수정했다. 위 초기 실패를 통과 결과에 포함하지 않는다.

전리품 선별·전훈 정리·몬스터 경험치의 기획/효과는 변경하지 않았다. 전리품 선별을 희귀 이상 확률 보정으로 구현하기 전에 한국어로 기획 확인이 필요하다. 기본 보상은 해당 패시브와 독립적으로 동작한다.

## 최종 검증

- UE 5.8.3 `ProjectWEditor Win64 Development` 빌드 성공. `Saved/Logs/EliteRuneBuild.log`.
- 최종 최초 구성은 종료 코드0, 오류·경고0. `EliteRuneConfigure.log`. 새 프로세스 저장본/JSON 재임포트·Designer 바인딩·명시적 엘리트 검사는 `EliteRuneAssetAudit.log`와 [AssetAudit.json](AssetAudit.json)에 기록한다.
- `ProjectW.Runes.EliteRewardFlow` 1/1 통과. `Saved/Logs/EliteRuneFlow.log`. 시도 `BFEB90CF4B24A013B56EB8BEAE84217D`, 미션 배치 시드2701, 보상 시드2701. 분사(희귀)·숙련 수압(영웅)·수압(일반)의 세 후보를 실제 저장 UI로 표시했다. 닫기/재열기·부족/잘못된/중복 요청 후에도 후보를 유지하고 수압 한 개만 지급했다. 기존 써클에 장착한 다음 후속 일반 적의 실제 ProjectileHitCapsule 명중에서 진압량50(기본25+강화25)을 확인했다. 모든 기존 목표4/4 후 등록 탈출 성공과 같은 시도의 거점 결과 수신, 획득/미수령 보상·장착 효과 정리를 확인했다.
- 집중 검사의 경고는 기존 거점 `UCrowdManager`의 RecastNavMesh 탐색 경고1건이다. 보상/UI 오류는 없었다. 실행 시작 시 기존 외부 머티리얼의 재저장 권고도 보였으며 이번 보상 에셋 오류로 취급하지 않는다.
- 검사에서 실제 배치 벽 내부에 자동 발사 원점을 놓아 공격이 막힌 것을 발견했다. 검사 접근 위치만 스킬 투사체 스윕으로 고른다. 게임의 적·충돌·공격 판정을 우회하거나 변경하지 않았다.
- `Saved/EliteRuneRewardSelection.png`의 실제 화면을 시각적으로 확인했다. 기본 아이콘·한글 태그/효과·호환 술법/현재 써클이 읽혔다. 작은 캡처에서 버튼 문구가 두 줄로 접혀 `PolishDesigner.py`로 Designer의 자동 줄바꿈을 해제했다. 최초 Configure에도 같은 속성을 반영했다. 게임플레이 코드 변경은 없으며 저장본 검사에서 이 속성을 확인한다.
- 사용자 저장은 변경하지 않는 별도 UserDir 검사다. 자동 검사에는 검증용 최대 체력과 수치 관측용 임시 화염이 들어가므로 사람의 한 판 난이도·시인성/마우스 조작 합격으로 확대하지 않는다. 쿠킹/패키징은 실행하지 않았다.

상세 요약은 [Validation.json](Validation.json)을 따른다. 사용자 확인용 창은 한 개만 준비하고 사용자 결과 전에는 추가 플레이를 진행하지 않는다.

## 사용자 확인 순서

첫 출동의 골목과 마당 검증 사례에서 수뢰탄을 사용할 수 있는 상태로 시작한다. 첫 지정 적을 처치하면 가까운 통행 가능한 바닥에 청록빛 강화석 지점이 생긴다. F로 열고 세 후보의 효과·조건·호환 술법을 읽는다. Esc로 닫았다 다시 F를 눌러 같은 후보인지 확인한다. 하나를 받은 뒤 I에서 수뢰탄과 같은 써클의 빈 강화석 소켓에 넣고 후속 적/화점에 술법을 사용한다. 구조와 나머지 지정 적을 모두 처리하고 시작 지점에서 탈출한다. 귀환 뒤 이전 강화석과 장착 효과가 남지 않아야 한다. 전체 인벤토리 UI의 학습/연결 개선은 별도 후속 작업이다.

## 2026-12-10 입력 변경 — 사용자 결정

강화석 보상과 구조·게시판·포탈·탈출의 공통 상호작용은 F로 통일한다. 보상 후보는 F로 화면을 연 뒤 카드 버튼으로 선택한다. 플레이어 술법 단축바 기본값은 마우스 왼쪽·오른쪽·Q·E·R 다섯 칸이다. 기존 술법4의 F를 E로 옮기고 술법5의 R을 추가한다. 결과 화면의 복귀/재시도도 F로 옮겨 R을 술법에 사용할 수 있게 한다. 복귀 F 바인딩은 공통 상호작용 입력을 소비하지 않으며 기존 결과 승인 조건을 따른다.

상위 `ProjectW 게임 기획.md` 5.6·6.1과 `ProjectW 스킬 시스템 설계.md`에 입력 계획과 써클/입력 독립성을 반영했다. 이 두 원본은 Unreal 저장소 상위에 있으므로 이번 브랜치에서 공유할 결정은 이 기록에도 남긴다. 기존 검증 결과의 E 기록은 당시 실행 이력으로 보존한다.

[Epic UE 5.8 UInputMappingContext](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput/UInputMappingContext?application_version=5.8)와 설치 InputMappingContext.h/EnhancedInputUserSettings.cpp를 대조했다. 5.8의 `DefaultKeyMappings`를 에디터에서 수정하고 다른 매핑의 수정자/트리거를 보존한다. 기존 엔진 키 프로필은 기본값 변경 뒤 이전 CurrentKey를 유지할 수 있으므로, 현재 공통 키와 충돌하거나 중복인 항목만 시작 시 보정한다. 유효한 사용자 재지정을 먼저 보존하고 빈 기본 술법 키를 사용한다. R의 예약 제한은 해제하고 F는 실제 공통 매핑을 통해 예약한다.

다섯 칸의 동적 위치는 기존 WBP의 BarPanel 폭을 나누어 계산한다. 술법 자리의 모양·글꼴·아이콘은 기존 Designer 항목을 유지하며 C++ 화면/박스 레이아웃을 새로 만들지 않는다. 전체 인벤토리 UI 개편은 포함하지 않는다. 입력 에셋 구성은 `ConfigureInput.py`, 새 프로세스 저장본 검사는 `InspectInput.py`다. 이번 키 수정에서는 전체 미션 자동 검사를 반복하지 않고 에디터 빌드·입력 에셋 검증과 사용자 창 한 개를 준비한다.

에디터 빌드는 성공했다(`Saved/Logs/EliteRuneInputBuild.log`). 입력 최초 구성과 새 프로세스의 저장본/컨트롤러 참조 검사는 종료 코드0, 오류·경고0이다(`EliteRuneInputConfigure.log`, `EliteRuneInputAudit.log`, [InputAssetAudit.json](InputAssetAudit.json)). 최초 검사에서 FKey의 네이티브 텍스트 임포트가 괄호 형식을 키 이름으로 읽은 것을 발견하여 KeyName 속성으로 바로잡았다. 최종 저장본의 실제 키는 F이며 관련 없는 기존 이동/공격 매핑이 보존됐다. 물리 키 누르기·다섯 칸의 실제 마우스 조작과 재지정 키 보정의 수동 결과는 사용자 확인 대기다.


## 사용자 인계

커밋된 깨끗한 작업 트리의 최종 Editor 빌드도 성공했다. 첫 미션(배치 시드2701) 사용자 확인용 창 하나를 1440×900 창 모드로 실행했다(PID 41692). 응답하는 실제 창 핸들과 프로세스 수1개, 미션 동선 검증·HUD 생성·새 시도 시작을 확인했다. 사용자 창에는 자동 입력/전투/추가 플레이 검사를 수행하지 않았다. 로그는 `Saved/Logs/EliteRuneUserPlay.log`다. 사용자의 실제 조작·가독성·한 판 결과는 피드백 대기다.

입력 변경 커밋 `4e94d5b`를 원격 브랜치에 푸시했다. 기존 창이 없는 상태에서 입력 확인용 플레이 창 하나(PID 19664)를 열고 응답하는 창과 미션 시작, `Hotbar input ready mappings=5`를 확인했다. `Saved/Logs/EliteRuneInputUserPlay.log`. 자동 조작은 수행하지 않았으며 F 상호작용과 다섯 키의 실제 조작은 사용자 확인 대기다.

## 2026-12-10 사용자 수용과 develop 반영

사용자가 현재 상태를 초기 버전으로 수용하고 develop 머지를 명시적으로 요청했다. 이 승인을 모든 입력/미션 조합의 상세 수동 검증 통과로 확대하지 않는다. 기존 빌드·보상 흐름·입력 저장본 검증 결과는 위 기록을 따른다. 이번 반영에서 게임플레이·에셋을 추가 수정하거나 플레이 창/전투 검사를 재실행하지 않는다.

요청한 작성 가이드는 기획서와 같은 상위 폴더의 `D:/MyProject/ProjectW/ProjectW 강화석 및 드랍 테이블 작성 가이드.md`에 저장했다. 이 위치는 Unreal Git 저장소 밖이다. 네 등급 정의의 행/ID·태그·지원 스탯, 출처별 상대 확률과 등급 내 가중치, 엘리트 연결, JSON 동기화, 별도 테이블의 등록 경계와 문제 확인 절차를 현재 소스·에셋·스크립트와 대조했다. 상위 게임 기획서 6.4에서 가이드로 연결하고 구현 상태도 초기 버전 완료로 갱신했다.
