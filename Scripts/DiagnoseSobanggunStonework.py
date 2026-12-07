"""FBX 임포트 시 제거된 삼각형과 코너 UCX의 실제 경계를 읽는다."""
import unreal,json
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
manifest=json.loads((P/'Scripts/SobanggunStoneworkManifest.json').read_text(encoding='utf-8'));results=[]
for item in manifest['assets']:
    m=unreal.load_asset(manifest['destination']+'/Mesh/SM_Sobanggun_'+item['id'])
    agg=m.get_editor_property('body_setup').get_editor_property('agg_geom')
    results.append({'id':item['id'],'source_triangles':item['triangles'],'unreal_triangles':m.get_num_triangles(0),'uv_channels':m.get_num_tex_coords(0),'convex_hulls':len(agg.get_editor_property('convex_elems'))})
(OUT/'ImportDiagnostics.json').write_text(json.dumps({'assets':results},indent=2),encoding='utf-8')
walls=[]
for ident in ('CornerWall','StraightWall'):
    m=unreal.load_asset('/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_'+ident)
    hulls=m.get_editor_property('body_setup').get_editor_property('agg_geom').get_editor_property('convex_elems')
    bounds=[]
    for hull in hulls:
        try:vertices=hull.get_editor_property('VertexData')
        except Exception:continue
        bounds.append({'min':[min(getattr(v,axis) for v in vertices) for axis in ('x','y','z')],'max':[max(getattr(v,axis) for v in vertices) for axis in ('x','y','z')]})
    walls.append({'id':ident,'hulls':bounds})
report={'assets':results,'wall_collision':walls}
(OUT/'ImportDiagnostics.json').write_text(json.dumps(report,indent=2),encoding='utf-8');unreal.log('STONEWORK_IMPORT_DIAGNOSTICS '+json.dumps(report))
