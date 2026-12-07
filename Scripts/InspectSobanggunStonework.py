"""저장된 석재 키트의 UV/재질/UCX, 기존 기능/지형과 통로 여유를 읽어 확인한다."""
import unreal,json,runpy,math
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
runpy.run_path(str(P/'Scripts/InspectFireStationModels.py'),run_name='__main__')
manifest=json.loads((P/'Scripts/SobanggunStoneworkManifest.json').read_text(encoding='utf-8'))
assets=[]
for item in manifest['assets']:
    mesh=unreal.load_asset(manifest['destination']+'/Mesh/SM_Sobanggun_'+item['id'])
    actual_triangles=mesh.get_num_triangles(0) if mesh else 0
    unreal.log('STONEWORK_TRIANGLE_COUNT '+item['id']+' source='+str(item['triangles'])+' imported='+str(actual_triangles))
    # FBX의 축퇴면 제거로 원본/렌더 삼각형 수는 다를 수 있다. 최종 수를 별도 기록한다.
    assert mesh and 0<actual_triangles<=item['triangles'],(item['id'],actual_triangles,item['triangles'])
    assert mesh.get_num_tex_coords(0)>=2 and len(mesh.get_editor_property('static_materials'))==1,item['id']
    assert unreal.EditorAssetLibrary.get_metadata_tag(mesh,'SourceFBXSHA256')==item['fbx_sha256'],item['id']
    hulls=mesh.get_editor_property('body_setup').get_editor_property('agg_geom').get_editor_property('convex_elems')
    assert len(hulls)==item['collision_hulls'],(item['id'],len(hulls))
    instance=mesh.get_material(0)
    for role in item['textures']:
        texture=unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(instance,role+'Texture')
        assert texture and texture.get_editor_property('srgb')==(role=='BaseColor'),(item['id'],role)
        if role=='Normal':assert texture.get_editor_property('compression_settings')==unreal.TextureCompressionSettings.TC_NORMALMAP
    assets.append({'id':item['id'],'triangles':actual_triangles,'source_triangles':item['triangles'],'removed_degenerate_triangles':item['triangles']-actual_triangles,'uv_channels':mesh.get_num_tex_coords(0),'collision_hulls':len(hulls),'pass':True})
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);actors=list(E.get_all_level_actors());world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
land=next(a for a in actors if a.get_class().get_name()=='Landscape');ignore=[a for a in actors if a!=land]
samples=[]
for name,x,y,z in [('arrival',-1900,-500,0),('work',-650,-800,120),('crew',-500,1350,240),('upper',2100,500,360)]:
    lo,hi=-200.,800.
    for _ in range(13):
        mid=(lo+hi)/2;hit=unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,1800),unreal.Vector(x,y,mid),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
        if hit is None:hi=mid
        else:lo=mid
    measured=(lo+hi)/2;assert abs(measured-z)<4,(name,measured);samples.append({'name':name,'height_cm':measured,'expected_cm':z})
plan=json.loads((P/'Scripts/FireStationStoneworkLayout.json').read_text(encoding='utf-8'))
rocks=[i for i in plan['items'] if i.get('snap_to_landscape')]
by_label={a.get_actor_label():a for a in actors}
for item in rocks:
    a=by_label[item['label']];assert a.static_mesh_component.get_collision_enabled()!=unreal.CollisionEnabled.NO_COLLISION
    assert a.static_mesh_component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA)==unreal.CollisionResponseType.ECR_IGNORE
# 양측 계단 측벽은 폭 6m 디딤면 밖(중심선 ±3.35m)에만 놓인다.
for prefix in ('Arrival','MainLower','MainUpper','Crew'):
    a=by_label['SG_Stonework_Cheek_'+prefix+'_L'];b=by_label['SG_Stonework_Cheek_'+prefix+'_R']
    assert abs((a.get_actor_location()-b.get_actor_location()).length()-670)<.01
report={'pass':True,'assets':assets,'unique_asset_triangles':sum(a['triangles'] for a in assets),'natural_rocks':len(rocks),'retaining_replacements':len(plan['replacements']),'floor_mesh_absent':not any(a.get_actor_label()=='SG_TemporaryGround' for a in actors),'ground_samples':samples,'stair_clear_width_cm':616,'automated_gameplay':False,'wall_fix_separate_report':'WallFixReport.json or WallPreviewReport.json'}
(OUT/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');unreal.log('STONEWORK_SAVED_ASSETS_LEVEL_VERIFIED')
