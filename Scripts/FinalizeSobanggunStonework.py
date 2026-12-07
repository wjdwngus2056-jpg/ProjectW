"""실제 제작/적용/확인 결과를 바탕으로 로컬 검토 페이지와 작업 기록을 만든다."""
import json,hashlib,html,shutil
from pathlib import Path
P=Path(__file__).resolve().parent.parent;OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
manifest=json.loads((P/'Scripts/SobanggunStoneworkManifest.json').read_text(encoding='utf-8'))
verification=json.loads((OUT/'Verification.json').read_text(encoding='utf-8'));assert verification['pass']
native={a['id']:a['triangles'] for a in verification['assets']}
wall=json.loads((OUT/'WallFixReport.json').read_text(encoding='utf-8'));assert wall['saved']
placement=json.loads((OUT/'PlacementReport.json').read_text(encoding='utf-8'))
layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
source=P/'Content/Level/L_Prototype_FireStation.umap'
receipt={'pass':True,'map':layout['map'],'map_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'model_actors':len(layout['items']),'assets':len(manifest['assets']),'unique_triangles':verification['unique_asset_triangles'],'rocks':placement['natural_rocks'],'wall_fixed':True,'vegetation_added':False,'automated_gameplay':False,'backup':'before/Content/Level/L_Prototype_FireStation.umap'}
(OUT/'AppliedToLevel.json').write_text(json.dumps(receipt,ensure_ascii=False,indent=2),encoding='utf-8')
cards=''.join('<article><a href="assets/{0}/{0}.blend"><img src="assets/{0}/preview.png" alt="{1}"></a><h3>{1}</h3><p>Unreal {2:,} triangles · UCX {3}</p><a href="assets/{0}/{0}_ModelingSource.blend">편집 원본</a></article>'.format(a['id'],html.escape(a['name_ko']),native[a['id']],a['collision_hulls']) for a in manifest['assets'])
comparisons=''.join('<section><h2>{1} — 같은 카메라·조명</h2><div class="compare"><img src="FireStation-before-{0}.png" alt="변경 전"><img class="after" src="FireStation-after-{0}.png" alt="변경 후"></div><label>변경 전 ← <input type="range" min="0" max="100" value="100" oninput="this.parentElement.previousElementSibling.lastElementChild.style.clipPath=\'inset(0 \'+(100-this.value)+\'% 0 0)\'"> → 변경 후</label></section>'.format(key,title) for key,title in [('overview','전체 배치'),('courtyard','본관 마당')])
page='''<!doctype html><html lang="ko"><meta charset="utf-8"><title>소방군 석재 환경 보강</title><style>body{font:16px/1.65 system-ui;background:#171b1a;color:#e7e8dd;max-width:1450px;margin:auto;padding:35px}h1,h2{color:#e5c592}a{color:#b9d4b6}p{color:#bdc6be}img{display:block;width:100%;border-radius:7px}section{margin:35px 0}.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:18px}article{background:#252c28;padding:15px;border-radius:10px}.compare{position:relative}.after{position:absolute;inset:0;width:100%;height:100%;object-fit:contain;clip-path:inset(0 0 0 0)}label{display:flex;gap:15px;align-items:center;margin:12px 0}input{flex:1}.pair{display:grid;grid-template-columns:1fr 1fr;gap:20px}@media(max-width:850px){.grid,.pair{grid-template-columns:1fr}}</style><h1>소방군 · 자연석과 석축 마감</h1><p>실제 Blender 제작물과 Unreal 저장 레벨의 촬영 기록. 식생·지붕 형태 보강은 후속 단계.</p>'''
page+=comparisons+'<section><h2>담장 코너 수정</h2><img src="FireStation-wall-joint.png" alt="방향 및 접합을 수정한 코너"></section><section><h2>컨셉과 현재 단계</h2><div class="pair"><div><img src="../../sobanggun-landscape-concepts-20261207/v001/C-linked-courtyards.png"><p>선택한 연결 마당 컨셉</p></div><div><img src="FireStation-final-concept.png"><p>현재 Unreal 레벨 · 동일 구도 비교용 카메라 저장</p></div></div></section><h2>개별 모델 11종</h2><div class="grid">'+cards+'</div><p>확인 통과: UV·1재질 슬롯·UCX·실제 마당 높이·계단 통로 폭. 자동 게임 입력 없음.</p></html>'
(OUT/'Review.html').write_text(page,encoding='utf-8')
rows='\n'.join('| '+a['name_ko']+' | `'+a['id']+'` | '+str(a['triangles'])+' | '+str(native[a['id']])+' | '+str(a['collision_hulls'])+' |' for a in manifest['assets'])
doc=f'''# FireStation 자연석·석축 마감 — 2026-12-07

연결 마당 컨셉에 맞추는 첫 환경 보강 단계다. 기존 실제 Landscape, 건물 4채와 기능 액터를 유지하고 자연석 5종 및 석축/계단 마감 6종을 제작·임포트했다. 식생과 부속동 지붕 보강은 후속 단계다.

## 적용

- 새 경로: `/Game/Assets/SobanggunEnvironment/StoneworkKit/{{Mesh,Material,Texture}}`.
- 석축 26개를 돌 전면이 코어보다 바깥으로 드러나는 A/B 모듈로 교체했다. 기존에는 코어 Y±0.28m가 원석 Y±약0.23m보다 돌출되어 표면을 가렸다.
- 자연석 {placement['natural_rocks']}개와 덮개/끝 마감/계단 옆면/참을 추가했다. 새 부재는 {placement['new_actors']}개이며 기존 건물과 기능 액터의 위치·방향은 그대로 유지했다.
- 계단 옆면은 중심선 ±3.35m, 폭 0.54m로 놓아 디딤면 사이 여유 6.16m를 확보했다. 돌 참의 평탄한 상면과 원래 15cm 계단 단높이를 유지했다.
- 흙 표면의 반복 법선을 이음매 없는 타일로 교체하고 매크로 토양 색을 조정했다. 실제 Landscape 높이와 16개 충돌 컴포넌트는 유지했다.
- 본관 뒤 `SG_UpperWallCorner`는 UE 좌표에서 서쪽/남쪽 팔이 필요한 yaw -90으로 수정했다. 두 팔 길이 150cm에 맞춰 직선 구간을 `(3500,1050,360)` / `(3350,1200,360)`까지 연결했다. 직선 부재 2개를 추가하고 모두 길이 3m 이하로 분할했다. 코너 메시 재임포트는 하지 않았다.

## 모델

| 모델 | ID | Blender 삼각형 | Unreal 삼각형 | UCX |
| --- | --- | ---: | ---: | ---: |
{rows}

큰 절리면과 작은 풍화 요철은 형상으로, 화강암 광물 입자는 BaseColor/Normal/Roughness로 표현한다. 모든 완성 메시에는 UV0 아틀라스와 재질 1개가 있으며 Unreal에서 lightmap UV1을 생성했다. 절리/베벨 교차점의 0.1mm 이하 축퇴 형상을 원본에서 정리한 뒤 내보낸다. 편집 부재와 완성본 Blender 파일을 별도로 보존한다. 빌드 도우미는 AST에서 지정한 함수 정의만 재사용하여 과거 일괄 제작 루프가 실행되지 않게 했다.

원본과 렌더 삼각형 수는 FBX 빌드의 축퇴면 제거로 구분해 기록했다. 최종 Unreal 고유 메시 합계는 {verification['unique_asset_triangles']:,} triangles이며, 남은 미세 축퇴면 제거 및 일부 tangent/binormal 임포트 경고는 `ImportClean.log`와 `Verification.json`에 보존했다. UV 채널·재질 연결·UCX는 최종 저장본을 다시 읽어 확인했다.

## 확인과 기록

원본/FBX/PBR/미리보기/적용 전 백업/동일 카메라 비교: `D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001`. `Review.html`, `Verification.json`, `WallFixReport.json`, `AppliedToLevel.json`을 함께 보존했다. 최종 모델 배치 {len(layout['items'])}개. 단차는 0/120/240/360cm이며 실제 지형 충돌 질의로 확인했다. UV·재질·UCX와 계단 통로 폭을 확인했고 자동 게임 입력·쿠킹/패키징은 실행하지 않았다. 비교 촬영의 조명은 변경하지 않았다.

재현 스크립트: `BuildSobanggunStonework.py`, `GenerateFireStationStoneworkLayout.py`, `ImportSobanggunStonework.py`, `ApplyFireStationStonework.py`, `FixFireStationUpperWall.py`. 최초 Apply는 기존 건물/기능 액터 배치 보존을 확인한 뒤 새 소유 태그만 추가한다. 후속 수동 편집 상태에서는 작업 전 백업/명세를 먼저 확인한다.

기준: Epic [FBX Static Mesh Pipeline](https://dev.epicgames.com/documentation/unreal-engine/fbx-static-mesh-pipeline-in-unreal-engine)의 UCX 이름과 별도 FBX/명시적 재질 연결, [Physically Based Materials](https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine)의 비금속/거칠기 원칙을 사용했다. 기존 공유 마스터와 승인된 건물 에셋은 수정하지 않았다.
'''
(P/'Docs/FireStationStonework.md').write_text(doc,encoding='utf-8')
print('STONEWORK_DELIVERY_READY',len(manifest['assets']),len(layout['items']))
