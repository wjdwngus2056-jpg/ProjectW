# 스킬 트리 개편 작업 기록 — 2026-12-09

기준: develop `a69ea9b`, `feature/skill-tree-rework`. 설치 엔진은 UE 5.8.3(CL 58210709). 상위 AGENTS.md와 코드 구조·게임 기획·스킬 시스템 설계·프로토타입 지침 및 기존 거래/써클/저장/UMG 경로를 먼저 확인했다.

## 구현 전 공식 사례 대조

- [Epic Data Driven Gameplay Elements, UE 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/data-driven-gameplay-elements-in-unreal-engine?application_version=5.8): `FTableRowBase`, 안정 행 이름, 에셋 참조와 에디터 재임포트 패턴을 유지한다. 명칭·설명·좌표·비용·선행·준비 상태는 기존 DT_SkillTree, 수치는 효과 DataAsset/Ability Blueprint 기본값이 소유한다. 런타임 상태를 정의에 저장하지 않는다.
- [Epic UDataTable, UE 5.8](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UDataTable?application_version=5.8) 및 설치 엔진 `Engine/Classes/Engine/DataTable.h`: 기존 JSON import/export와 저장 에셋의 재로드 검증을 사용한다. 기존 ID와 참조 경로는 바꾸지 않는다.
- [Epic UMG Editor Reference, UE 5.8](https://dev.epicgames.com/documentation/unreal-engine/umg-editor-reference-for-unreal-engine?application_version=5.8) 및 설치 `UMG/Public/Blueprint/WidgetTree.h`, `UMGEditor/Public/WidgetBlueprint.h`: 현 UMG 부모는 네이티브 임시 배치를 만들고 있다. 기존 WBP_SkillTree에 Designer 계층과 명명 연결점을 저장하고 C++은 값 적용·ID 요청·동적 노드 연결만 담당하도록 전환한다. 공통 써클의 도메인·드래그 검증은 재사용한다.

## 호환 및 범위

- 기존 7개 NodeId와 AbilityId, 기본 제공 Fire.BasicBolt를 보존한다. Fire.WaterPulse의 새 선행은 기본 제공 노드뿐이다. 디스크 로드 성공 후 후보 사본에 기본 노드를 보강하고 전체 검증·원자 저장이 성공해야 게시한다. 알 수 없는 ID나 다른 누락 선행은 계속 차단하며 저장을 초기화하지 않는다.
- 영구 패시브는 습득 상태에서 계산한다. 접촉 누적·연격·구조 이동 가속·보호는 Actor/실행 수명이다. 미션 한정 강화석 저장/정리는 Items의 기존 경로를 유지한다.
- 현재 AI 프로필에는 전투 역할·사용 술법 ID가 있으나 엘리트 등급, 공개 허용 정보, 엘리트 강화석 보유/드랍 계약은 없다. 보스는 엘리트 공개 데이터로 간주하지 않는다. 간파·전리품 선별·전훈 정리는 의존 기능 준비 전 구매 거부한다.
- 동료 구호·호위 태세는 같은 팀의 생존한 체력 수신자와 거리·시야를 검사한다. 기존 아군 AI/검증 대상에 공통 실행할 수 있으며 정식 동료 편성·스토리 합류는 후속이다.

## 적용한 조정 초안

- 기본 제공 수뢰탄은 기존 `Test_Bolt`다. 새 진행은 이것만 제공하고 2써클의 무료 낙수격 초기값은 비웠다. 기존 저장의 2써클/단축바/낙수격 습득은 보존한다. `LegacyInitialNodeId`는 기존 디스크 기록의 구형 기본/특수 슬롯 이행에만 적용한다. 구형의 암묵적 낙수격 기본 장착은 보존하고, 명시한 근접/회복 선택이 있으면 그 선택이 우선한다. 이미 써클 형식인 저장은 이행을 반복하지 않는다.
- 구급술 25 회복·8초, 구급 숙련 +15, 보급 계획 +1000bp(10%)는 기존값을 유지한다. 구급술·일격도 같은 ID의 데이터 전용 자식 BP를 제공해 기본 수치를 편집할 수 있다.
- 물길 조절: 연속 접촉 초당 +10%, 최대 +50%. 다른 가연성 부위/벽/빗나감/입력 종료에 집중을 초기화한다. 젖은 터: 실제 진압 완료에 +3초.
- 구조 숙련: 구조 성공 뒤 5초간 이동 속도 +20%. 기존 방향별 걷기/달리기 곡선에 합성한다.
- 동료 구호: 600cm 안, 시야가 닿는 가장 가까운 부상 아군 1명, 25 회복·8초. 호위 태세: 같은 거리의 생존 아군 1명, 5초간 피해 30% 감소·10초. 중립·자기 자신·사망·비활성 대상은 제외한다.
- 격퇴타: 기존 일격 판정·20 피해·0.8초 예고를 재사용하고 밀침 속도 600, 후딜 0.4초·쿨다운 2초. 발놀림은 후딜을 50% 줄인다. 후딜 동안 새 술법 실행을 거부하며 장착 교체로 회피할 수 없다. 걷기/회피 애니메이션은 새로 차단하지 않는다.
- 횡격: 220cm·반각 85도에 있는 모든 유효 적을 Actor당 한 번씩 타격한다. 기존 일격은 180cm·반각 60도·가장 가까운 한 명을 유지한다.
- 연격 숙련: 3초 안에 서로 다른 근접 기술을 연속 명중시키면 두 번째 기술의 피해 +25%. 두 번째 기술이 다수를 맞혀도 하나의 강화 타격으로 처리하며 한 쌍을 소비한다. 빗나감·시간 초과는 연속을 끊는다.
- 정탐: 1200cm 안의 생존 적을 5초 표시·12초 쿨다운. 기존 DrawDebug 임시 표현을 재사용하며 정식 연출은 후속 교체한다. 엘리트 등급이나 비공개 인벤토리를 추론하지 않는다.
- 기존 7개 비용은 보존했고 신규 비용 20~40은 프로토타입 조정값이다. 확정 밸런스로 승격하지 않는다.

## 다음 강화석 작업 연결점과 결정 질문

후속 별도 브랜치에서 강화석 정의 DataTable → 엘리트 구성/드랍 확정 → 월드 획득 요청 → `UWInventoryComponent` 미션 한정 보유 → 기존 써클 소켓/태그·지원 기능 검사 → 실행 스냅샷 보정 순서로 연결한다. 이번 영구 `FWSkillTreeBenefits`를 미션 강화석으로 변환하거나 저장하지 않는다.

- 엘리트는 어떤 명시적 등급 데이터로 분류하며, 전리품 선별의 확률 가산은 퍼센트포인트와 배율 중 무엇인가?
- 간파는 술법 이름·태그·장착 강화석 중 어디까지 공개하며, 식별 조건은 무엇인가? 현재 공개 가능한 엘리트 데이터는 없다.
- 성공 미션 경험치의 수신자·확정 시도·중복 지급 정책은 무엇인가? 전훈 정리는 그 정책과 연결한 뒤 활성화한다.
- 정식 동료 편성·스토리 합류는 별도 설계한다. 현재 지원술의 같은 팀·체력 수신 계약을 유지한다.
- 근접 연격의 3초·한 쌍 소비, 후딜 범위와 모든 신규 수치는 플레이 피드백 후 조정할 초안이다.

## 검증

- `SkillTreeReworkBuild.log`: UE 5.8.3 Development Editor 빌드 성공. 로컬 빌드 메모리 정체는 `-NoUBA -MaxParallelActions=2`로 해결했다.
- `SkillTreeReworkConfigure.log`: 에셋 저장 종료 코드 0, 오류/경고 0. Python bool 노출명과 UMG 부모/Designer 버튼의 이름 연결을 수정한 후 최종 저장했다. `BindWidgetOptional`로 부모 필드와 Designer 변수를 연결한다.
- `SkillTreeReworkAssetAudit.log`: 새 프로세스 재로드 종료 코드 0, 오류/경고 0. 네 계열·20개 노드·직접 선행·표시 원문·좌표·비용·기존 AbilityId·17개 효과·3개 구매 차단·기존 메뉴 등록·Designer 연결을 확인했다. FText 현지화 키는 원문으로 변환해 대조했다. 결과: `SavedAssetAudit.json`.
- `SkillTreeReworkTests.log` / `Saved/SkillTreeReworkTests/index.json`: 기존 SkillTree 범위 2/2 성공, 오류/경고 0. 거래 검사에만 요청 범위의 저장 보강·준비 중 비용 보호·실제 지원/근접 실행을 추가했고 기존 CircleLoadout도 통과했다. 결과 요약: `Validation.json`.
- 기본/특수 구형 저장과 현재 써클 저장을 모두 확인했다. 낙수격 선행 추가 후 무료 수뢰탄만 보강하고 재화·이전 습득·명시한 장착·영수증을 유지했다. GUID 테스트 슬롯의 이전 저장 은행 바이트가 동일하며, 실제 사용자 진행 두 사본도 검증 전후 SHA-256이 동일하다. 사용자 저장을 테스트에 덮어쓰지 않았다.
- 기존 미션·첫 보스·AI 프로필·화염탄 에셋·단축바 정의·미션 한정 강화석 지급/정리 데이터는 수정하지 않았다. 이번 화면에는 적 Fire Bolt를 표시하는 새 위치가 없어 표시명을 추가할 대상이 없었다.
- 한 판 실제 사용자 조작·체감과 탈출/거점 왕복은 사용자 검토 대상이다. 쿠킹·패키징은 실행하지 않았다.


## 사용자 검토 창

2026-12-09 21:41 KST, 기존 Unreal 플레이 프로세스가 없음을 확인한 뒤 거점 시작 `-game` 창 **1개**를 열었다. `SkillTreeReworkUserReview.log`에서 기존 진행 준비(Revision 31, 재화 660, 습득 4, 보상 영수증 8), 게시판 3개 미션과 `Station Ready`를 확인했다. 응답 중인 창 하나를 준비했고 입력은 주입하지 않았다. 시작 후에도 기존 저장 두 사본의 SHA-256은 동일하다.

검토 순서: `[K]` → 멸화/구명/무예/병법 전환 → 이름·직접 선행·비용과 병법 준비 중 사유 확인 → 보유 재화 범위에서 구매 → 액티브를 왼쪽 써클에 놓고 단축바에 배정 → 미션에서 사용. 동료 구호·호위 태세는 유효한 같은 편 체력 수신자가 있을 때 사용할 수 있다. 실제 마우스 드래그·키 복원·패시브 체감·한 판 성공과 귀환은 사용자 피드백 대기다. 사용자 결과 전 추가 플레이 창이나 자동 플레이를 실행하지 않는다.

## 사용자 피드백 — Designer 문자가 대체 기호로 표시됨

사용자 화면에서 Designer 정적/동적 텍스트가 LastResort 글리프로 표시되고 트리 카드가 비어 있음을 확인했다. 기존 검증은 표시 문자열과 클래스 기본값만 확인해 실제 저장 폰트·중첩 위젯 인스턴스의 설정을 놓쳤다.

수정 전 대조: [Epic Font Asset and Editor, UE 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/font-asset-and-editor-in-unreal-engine?application_version=5.8), [Epic UFont](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UFont?application_version=5.8), 설치 엔진 `SlateFontInfo.h`·`CoreStyle.cpp`·`UserWidget.cpp`·`WidgetBlueprintGeneratedClass.cpp`. `FCoreStyle::GetDefaultFontStyle`은 C++용 `TSharedPtr<FCompositeFont>`를 사용하며 이 필드는 UPROPERTY가 아니다. 저장 UMG는 영구 `UFont` 에셋 참조를 사용해야 한다. 디자이너 글꼴 크기·배치·문구는 유지하고 유효하지 않은 폰트만 `/Engine/EngineFonts/Roboto`로 보강한다. 중첩 그래프의 카드 템플릿과 실제 런타임 위젯 트리도 별도로 검증한다.


수정 결과: 저장 에셋의 `Font=None`을 영구 Roboto UFont 참조로 바꾸고, 중첩 `SkillGraph` 인스턴스의 `GraphTemplate=None`을 WBP_SkillTreeNode로 보강했다. CDO 설정만 검사하던 기존 범위에 중첩 인스턴스·폰트 영구 참조·실제 위젯의 스냅샷 적용·각 계열 카드 5개 생성을 포함했다. 값 전달이 초기 Slate 생성보다 먼저 와도 Designer 연결점을 다시 찾도록 했다. 노드 템플릿은 Designer 인스턴스에서도 조정할 수 있다.

- `SkillTreeDisplayFixBuild.log`: UE 5.8.3 Editor 빌드 성공.
- `SkillTreeDisplayRepair.log`: 표시 에셋 보강 종료 코드 0. 기존 Designer 배치·문구·글꼴 크기는 보존했다.
- `SkillTreeDisplayAudit.log` 및 통합 `SkillTreeDisplayFullAudit.log`: 저장 폰트·중첩 템플릿·실제 UObject 위젯 생성/스냅샷/4계열×5카드 검사 종료 코드 0, 오류/경고 0. Commandlet에는 SlateApplication이 없으므로 화면 생성은 하지 않고 값 적용과 위젯을 검사한다. 게임 화면의 실제 렌더링은 아래 창에서 별도 관찰했다.
- 표시 수정과 headless 검증 중 사용자 진행 두 사본은 SHA-256이 동일했다. 저장·구매·장착 도메인 코드는 변경하지 않았다.
- 2026-12-09 21:52 KST 기존 검토 창을 종료한 뒤 교체 창 **1개**를 열었다. 21:53~21:54 `computer-use`로 실제 ProjectW 화면에서 한글 제목·재화 660·네 계열 탭·무예 카드 5개·연결선·격퇴타 설명이 읽히는 것을 확인했다. 새 로그에 LastResort 폰트 요청이나 그래프 표시 오류가 없다. 사용자 입력과 구분해 구매·장착·전투 입력은 주입하지 않았으며, 열려 있는 검토 창은 그대로 유지한다.


## 사용자 승인과 develop 머지

2026-12-09 사용자가 현재 상태를 승인하고 `develop` 머지를 요청했다. 한글 폰트·노드 표시 수정 `f955171`을 포함한 초기 버전을 승인 상태로 기록한다. 기존 빌드·저장/장착·실제 화면 검증을 근거로 머지하며 게임플레이나 에셋은 추가 변경하지 않는다. 한 판 성공/탈출·거점 왕복 전체의 확인과는 구분한다. 강화석 정의 DataTable·엘리트 드랍·획득·써클 강화 연결은 후속 별도 브랜치에서 진행한다.
