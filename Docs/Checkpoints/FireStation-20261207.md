# FireStation 배치 재설계 전 체크포인트 — 2026-12-07

사용자 요청으로 외곽 담장과 마당 배치 재설계를 시작하기 직전의 저장 상태를 보존한다.

- 작업 브랜치: `feature/firestation-courtyard-rework`
- 고정 복원 태그: `checkpoint/firestation-before-courtyard-20261207`
- 레벨: `/Game/Level/L_Prototype_FireStation`
- 실제 Landscape와 높이 0/1.2/2.4/3.6m 마당, 건물 4채, 자연석/석축/계단 마감 및 본관 뒤 코너 접합 수정까지 포함한다.
- 당시 남아 있던 AI Blackboard 및 UI 문서 변경도 현재 저장 상태 그대로 포함한다.

사용자가 LFS를 사용하지 않고 브랜치로 작업을 구분하는 방향을 선택했다. 기존 `Content/Assets/*` 제외 규칙을 유지하며 해당 경로의 모델·재질·텍스처 에셋 531개는 커밋하지 않는다. 에셋 파일은 로컬에 그대로 남는다. Python 캐시, Saved, Intermediate 및 빌드 산출물도 제외한다. 같은 이름의 JSON은 현재 로컬 에셋의 파일 목록과 SHA-256을 기록한 참조 자료이며 에셋 복구 데이터는 아니다.

이 체크포인트는 추적 대상인 레벨 배치·스크립트·문서 등을 보존한다. 저장소 밖 `D:/MyProject/artifacts`의 Blender/FBX 제작 원본과 과거 렌더 기록도 기존 버전 폴더에 남으며 Git 커밋에는 포함하지 않는다. Git 복원 시점의 레벨을 재현하려면 제외된 `Content/Assets` 로컬 에셋도 유지되어 있어야 한다. 제외된 에셋의 후속 변경은 브랜치 사이에 공유되므로 이 커밋만으로 에셋 내용까지 되돌아가지는 않는다.

안전하게 확인하려면 현재 변경 사항을 먼저 보존한 뒤 다음처럼 별도 브랜치를 만든다.

```sh
git switch -c restore/firestation-checkpoint checkpoint/firestation-before-courtyard-20261207
```

원격 푸시와 LFS는 이 체크포인트 작업에 포함하지 않는다.
