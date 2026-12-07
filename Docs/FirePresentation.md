# 공용 화염과 점진적 그을림

2026-12-07. 기존 `L_Prototype_Mission`의 가연성 소품·바닥 13개에 공용 표현을 연결한다. 발화·스킬 진압·확산·연소 내구도·5초 재점화 금지·미션 목표는 [SkillFire](./SkillFire.md)의 기존 규칙을 사용한다.

## 책임과 적용

- `UWFireStateComponent`: 기존 상태·판정을 소유한다. `GetBurnFraction()`은 소모된 내구도 비율이며 진압·재발화로 회복하지 않는다. 미션 정지·재개는 연출에도 알린다.
- `UWFirePresentationComponent`: 상태 전환을 즉시 읽고 기본 0.1초마다 그을림을 갱신한다. CPD 슬롯 0은 누적 연소율, 1은 표현용 잔열, 2는 Actor별 무늬 시드다. 진압 후에는 기본 2.5초 동안 잔열만 식힌 뒤 조회 Tick을 종료한다. 내구도·재점화 판정에는 영향을 주지 않는다. 원본 머티리얼을 매 대상별 동적 인스턴스로 만들지 않는다.
- `AWFireSource`: 기존 소품·타일 호스트. 임시 대체 화염과 완전연소 후 재 메시·몸체 충돌 정책을 유지한다. Niagara 루프의 제어는 공용 컴포넌트에 맡긴다.
- `UWFireAssetBuilder`: Python에서 호출하는 에디터 전용 에셋 구성 보조 기능. 엔진의 경량 템플릿을 복제하고 프로젝트 에셋만 변경한다. 엔진 Stateless 내부 API 의존성은 에디터 빌드에 한정하므로 엔진 업그레이드 시 이 도구를 확인한다.

다른 Actor에는 FireState와 FirePresentation을 조합하고 FlameSystem을 지정한다. `Fire.Surface` 태그 메시가 있으면 그것만 사용하며, 없으면 `Fire.Ignore` 이외의 메시를 사용한다. 재·장식 메시에는 `Fire.Ignore`를 부여한다. `Fire.Flame` 태그의 기존 Niagara 컴포넌트가 있으면 연결하고, 없으면 런타임 컴포넌트를 생성·정리한다. 일반 Static/Skeletal Mesh의 크기와 위치를 사용하며 정밀 표면 샘플링을 강제하지 않는다.

`MF_FireScorch`는 BaseColor, Roughness, BurnAmount, LocalPosition, Heat, Seed를 받아 탄 표면색·거칠기·EmberEmission을 반환한다. 기존 텍스처 결과를 입력에 연결하면 원래 외형을 보존할 수 있다. CPD 슬롯 0~2를 다른 기능과 공유하지 않는다. 스킨 이전 로컬 위치를 정점 보간한 좌표로 3방향 투영하여 UV 이음새와 움직이는 대상의 무늬 미끄러짐을 줄인다. 투명 표면·지형·인스턴스별 연소 상태는 이번 직접 검증 범위에 포함하지 않는다.

## 에셋과 조정값

공용 에셋은 `/Game/Actors/Fire` 아래에 둔다.

| 에셋 | 용도 |
| --- | --- |
| `Materials/MF_FireScorch` | 원본 색·거칠기와 누적 그을림을 혼합하는 함수 |
| `Materials/M_FireSurface`, `MI_FireWood`, `MI_FireGround` | 기존 테스트 소품·바닥에 사용하는 공유 표면 |
| `Materials/M_FireFlame`, `M_FireSmoke`, `M_FireEmber` | 화염 플립북 및 간단한 연기·불티 스프라이트 |
| `Textures/T_Flame02_16x4` | Unity Labs Paris/Thomas Iche의 CC0 화염 64프레임. 2048x1024, 프레임당 128x256 |
| `Textures/T_BurnNoise` | 직접 구운 512x512 주기성 마스크. R 큰 얼룩, G 미세 침식, B 뒤틀린 균열 |
| `Materials/ModelSamples` | 제작된 모델의 원본 PBR 표면을 보존한 화재용 머티리얼 복제본 |
| `VFX/NS_FireLoop` | Flames·Smoke·Embers의 경량 이미터 3개 |
| `VFX/NET_Fire` | 거리·동시 실행 수에 따른 재개 가능한 연출 컬링 |

v3는 기본 미리보기에서 초당 화염 12개, 연기 4개, 불티 3개를 사용한다. 64프레임 플립북의 일렁이는 윤곽은 유지하고 주황 외곽·노란 몸체·밝은 중심의 세 색 단계로 단순화한다. `FlameBrightness` 기본값은 2다. 화염 수명은 1.45~1.9초이며 Niagara SubUV Animation이 16x4 프레임을 재생한다. 하단 피벗과 느린 상승 속도를 사용한다. 연기 수명은 1.1~1.65초, 불티는 0.55~0.9초다. 진압 시 새 입자는 중단하고 이미 발생한 입자만 수명에 따라 사라진다. 동적 조명·그림자·입자 충돌·3D 유체 시뮬레이션은 사용하지 않는다.

대상의 바닥부터 높이 절반까지 불꽃의 뿌리를 분산한다. 면적·긴 축·높이로 불꽃 크기와 밀도를 계산하여 지붕 위에만 뜨거나 큰 모델의 중앙에 작은 불만 남는 표현을 줄인다. 작은 대상의 기본 불꽃 높이는 최소 135cm이며 강도에 따라 75~100% 크기로 보정한다. 큰 대상에는 이전 450cm 발생 영역 제한과 1.4배 크기 제한을 적용하지 않는다. 대상당 Niagara 컴포넌트는 하나이고 최대 강도 발생량은 초당 12~32개다. `FlameSizeMultiplier`와 `SurfaceHeightOffset`으로 개별 아트 보정이 가능하다. 메시 경계 상자에 의한 근사 배치이므로 복잡하게 비어 있는 모델의 정확한 표면 부착까지 보장하지 않는다.

경량 Niagara는 내부 정규화 나이를 `ParticleRelativeTime`으로 자동 출력하지 않는다. v2는 이 입력으로 화염·연기 투명도를 계산하여 결과가 0이 됐고 불티만 보였다. v3는 `Dynamic Material Parameters`의 X에 0→1 나이 곡선을 기록하고 세 머티리얼이 `DynamicParameter0.X`를 읽는다. 머티리얼에서 기본 나이 입력에 의존하지 않는다. 발생량 바인딩은 0.25초 루프마다 평가한다.

그을림은 사인파 대신 좌표를 뒤튼 주기성 fBm과 세포 경계를 오프라인 텍스처로 굽는다. Actor마다 무늬 오프셋을 달리하고 큰 얼룩에 미세 침식을 섞는다. 탄 경계와 균열 일부의 붉은 발광은 같은 마스크와 잔열 값에서 계산한다. 발광은 표면 표현이며 주변 조명의 보장을 뜻하지 않는다. 표면 마스크는 3방향 투영으로 3회 텍스처를 읽으므로 최초 단색 셰이더보다 비용이 증가한다.

NET_Fire의 초기 조정값은 최대 거리 5000cm, 최대 활성 64개, 거리 기반 중요도, 0.5초 간격 평가다. 성능 보장 수치가 아니며 실제 전투 장면의 CPU/GPU 비용에 따라 조정한다. 컬링은 연출만 생략하고 가연성 판정을 정지하지 않는다. 그을림 함수는 단순한 색·거칠기 혼합이며, 함수로 묶었다는 이유만으로 셰이더 비용이 사라지지 않는다.

## 재구성

`Scripts/PrepareFireTextures.py --flame-archive <Flame02-flipbooks.zip>`로 원본 아틀라스를 보존하고 노이즈 마스크를 재생성한다. NumPy/Pillow는 오프라인 제작에만 필요하다. 원본 출처·다운로드 URL·압축 파일 SHA256·격자·노이즈 시드는 `SourceArt/Fire/Sources.json`에 기록한다.

에디터 빌드 후 `Scripts/ConfigureFirePresentation.py`를 실행한다. 엔진 템플릿은 읽기 전용으로 복제한다. 소유 버전 메타데이터가 있는 공용 에셋만 재구성하고 기존 두 가연성 BP와 미션의 13개 표면을 연결한다. 제작 모델 배치는 그 다음 `Scripts/ConfigureFireModelSamples.py`로 구성한다. 화재 설정값은 연결 전후 동일한지 확인하며 Actor를 재생성하지 않는다. 이미 배치된 모델과 표면을 유지하며 화염만 갱신할 때는 `Scripts/ConfigureFireFlames.py`를 사용한다. 공용 입자 머티리얼 작성 코드는 `Scripts/FireParticleMaterials.py`다.

모델 비교 대상은 물통·장비걸이·북·게시판과 디딤돌·수로 6종이다. 기존 XY 배치를 유지하고 메시 피벗에 맞춰 바닥 높이와 균일 크기만 조절한다. 원본 모델·머티리얼은 수정하지 않고 원본 PBR 인스턴스의 복제본에 그을림을 연결한다. 돌 표면도 가연성 대상에 포함한 것은 연출 비교용이며 최종 소재별 가연성 분류를 확정한 것이 아니다. 배치 내역은 `Docs/FireModelSamples.json`이다.

원본 모델·원본 PBR 리소스는 기존 `.gitignore` 정책에 따라 Git에서 제외된 `Content/Assets/SobanggunGwancheong`과 `Content/Assets/SobanggunEnvironment/FireStationBase`에 있다. 모델 비교 배치와 `Materials/ModelSamples` 복제본을 사용하려면 해당 리소스를 별도로 보유해야 한다. 이 작업은 원본 모델을 Git에 추가하거나 기존 제외 정책을 변경하지 않는다. 공용 화염·그을림 에셋과 제작에 필요한 `SourceArt/Fire` 텍스처 원본·출처는 함께 버전 관리한다.

최초 수정 전 맵·BP 복사본은 `Saved/FirePresentation/Before`에 보관한다. 수동으로 다듬은 공용 에셋을 보존할 때에는 이 제작 스크립트를 재실행하지 않는다. 구성 보고서는 `Saved/FirePresentation/ConfiguredAssets.json`이다.

v2 직전은 `Saved/FirePresentation/BeforeV2`, 모델 교체 직전 맵은 `Saved/FirePresentation/BeforeModelSamples`에 보관한다. 일반 에디터는 `-ExecCmds="py ..."`로 1회 준비하거나 수동으로 열며, `-ExecutePythonScript`의 keep-alive 알림을 유지하는 실행 방식은 사용하지 않는다.

## 참고한 표준 사례

- [Epic 화염 제작 예제](https://dev.epicgames.com/documentation/en-us/unreal-engine/at12-adding-visual-effects-to-your-game): 경량 이미터·스프라이트·SubUV 애니메이션을 이용하는 기본 방향.
- [Niagara 성능 가이드](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-and-best-practices-for-niagara): 이미터 수·입자 수와 시스템 컬링을 제한한다.
- [Custom Primitive Data](https://dev.epicgames.com/documentation/en-us/unreal-engine/storing-custom-data-in-unreal-engine-materials-per-primitive): 반복 표면의 공유 머티리얼과 개별 그을림 수치를 분리한다.
- [Unity Labs 공개 플립북](https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks): 2016-11-28 Thomas Iche가 공개한 Flame02. 해당 페이지에서 이미지 시퀀스와 플립북의 CC0 공개를 확인하고 공식 다운로드 원본을 사용했다. Unity 프로젝트/코드 의존성은 없다.
- [Perlin/fBm 주기성 노이즈 API](https://perlin-numpy.readthedocs.io/latest/api.html): 격자 주기·다중 옥타브·보간 방식 참고. 패키지 코드 복사 없이 주기성 기울기 노이즈와 좌표 왜곡을 제작 스크립트에 구현했다.
- UE 5.8.3의 `NiagaraStatelessEmitter`, `NiagaraStatelessSpawnInfo`, `NiagaraStatelessModule_InitializeParticle`, `NiagaraStatelessModule_ShapeLocation` 엔진 소스를 확인하여 실제 배포 버전의 API에 맞췄다.
- v3는 같은 버전의 `NiagaraStatelessEmitterTemplate::BuildVariables`, `InitializeParticle::GetOutputVariables`에서 기본 출력에 NormalizedAge가 없음을 확인했다. `NiagaraStatelessModule_DynamicMaterialParameters`의 나이 기반 분포와 머티리얼 Dynamic Parameter를 사용해 명시적으로 전달한다.

## 검증 상태

- 2026-12-07 사용자가 현재 상태를 초기 버전으로 승인하고 커밋·PR 생성을 요청했다. 시각적 초기 버전 승인으로 기록하며 성능 실측이나 전체 미션 완료 검증을 대체하지 않는다.

- v3 `ProjectWEditor Win64 Development` 빌드 통과. `Saved/Logs/FireFlamesV3Build.log`.
- v3 화염 에셋 구성 종료 코드 0. `Saved/Logs/FireFlamesV3Configure.log`. 엔진 편집 알림의 `FField::GetFName` 경고 1건이 있으며 컴파일 오류는 없다.
- v3 새 프로세스 재로딩 종료 코드 0, 요약 오류/경고 0. 세 입자 머티리얼의 명시적 나이 입력과 기존 13개 모델·표면·화재 수치 보존 확인. `Saved/Logs/FireFlamesV3Reload.log`, `Docs/FirePresentationValidation.json`.
- 원인 조사 중 경량 이미터 미리보기에 SimCache 즉시 캡처를 적용한 진단 호출에서 에디터 접근 위반이 발생했다. 해당 호출·헤더와 시작 시 자동 진단 콜백을 제거하고 복구 빌드를 통과했다. 일반 에디터를 다시 열었으며 시작 스크립트는 에셋 창만 연다. 보고서 전송은 수행하지 않았다.
- v2의 아래 연결 검사는 실제 화염 표시를 검증한 기록이 아니다. 사용자가 불티만 보인다고 확인했고 v3에서 나이 전달 오류를 수정했다. v3의 최종 미션 시인성·진압 결과·성능 측정은 별도로 확인한다.
- 복구된 에디터에서 사용자가 직접 실행한 미션 플레이 창 하나를 수동 관찰했다. 소품과 바닥에 큰 주황·노란 화염이 표시되는 것을 확인했다. 별도 플레이 창·자동 게임 조작은 실행하지 않았다. 같은 세션 로그에 발화·진압·5초 후 재발화·완전연소 이벤트가 있으며 시인성·밀도·밝기의 최종 평가는 사용자 피드백을 따른다. 실제 CPU/GPU 비용은 아직 측정하지 않았다.

- v2 `ProjectWEditor Win64 Development` 빌드 통과. `Saved/Logs/FirePresentationV2Build.log`.
- v2 에셋 구성 종료 코드 0. 64프레임 플립북·주기성 마스크·잔열 함수와 13개 표면 연결, 화재 수치 동일 확인. `Saved/Logs/FirePresentationV2Configure.log`. BP 반영 과정의 `FField::GetFName` 경고 1건은 남으며, 머티리얼·Niagara 컴파일 오류는 없었다.
- 실제 모델 배치 구성 종료 코드 0, 요약 오류/경고 0. 소품 4종과 바닥 2종, 원본 PBR을 보존한 복제 인스턴스 6개를 연결했다. `Saved/Logs/FireModelSamplesConfigure.log`.
- 새 렌더링 초기화 프로세스의 읽기 전용 재로딩 종료 코드 0, 요약 오류/경고 0. `Ready=1`, 실행 가능한 경량 이미터 3개·유효 발생 정의·기본 발생량, 함수 입력 6개·출력 3개·표현식 16개, CPD 슬롯 0~2, 모델 표면 13개와 화재 수치 보존 확인. `Docs/FirePresentationValidation.json`, `Saved/Logs/FirePresentationV2Reload.log`. 그래픽 기능을 끈 NullRHI에서는 Ready가 0이므로 해당 실행은 렌더링 준비 검증으로 사용하지 않았다.
- 일반 에디터의 1회 Python 준비 실행으로 열어 keep-alive 실행 알림을 남기지 않았다. 최초 재로딩 스크립트의 예전 머티리얼 경로 조건을 모델 복제본 경로에 맞춰 수정한 뒤 별도 재로딩으로 확인했다. 현재 에디터 로그는 `Saved/Logs/FirePresentationV2Editor.log`다.
- 사용자가 직접 열어 둔 미션 플레이 창 하나에서 실제 모델과 붉은 연소 경계 표시를 관찰했다. 추가 플레이 창이나 자동 플레이는 실행하지 않았다. 사용자에게 화염의 크기·밀도, 무늬 반복감, 물 스킬 진압 후 잔열 소멸 확인을 맡긴다. 발화·진압·재발화·완전연소의 최종 플레이 판정과 성능 프로파일은 사용자 확인 대기다. 쿠킹·패키징은 실행하지 않았다.
