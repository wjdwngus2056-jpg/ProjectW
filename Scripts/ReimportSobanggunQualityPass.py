"""승인된 57종을 같은 경로에 갱신하고 FireStation의 참조/기능 배치를 보존한다."""
import unreal
import importlib.util,json,hashlib
from pathlib import Path

PROJECT=Path(unreal.Paths.project_dir()).resolve()
ROOT=Path('D:/MyProject/artifacts/sobanggun-quality-reimport-20261207/v001')
AUDIT=PROJECT/'Saved/SobanggunQualityReimport'; AUDIT.mkdir(parents=True,exist_ok=True)
PLAN=json.loads((ROOT/'ImportPlan.json').read_text(encoding='utf-8'))
LAYOUT=json.loads((PROJECT/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
LIB=unreal.EditorAssetLibrary
MATS=unreal.MaterialEditingLibrary
EDITOR=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

def vector(v): return [round(float(n),5) for n in (v.x,v.y,v.z)]
def state():
    rows=[]
    for actor in EDITOR.get_all_level_actors():
        rotation=actor.get_actor_rotation()
        components=[]
        for c in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh=c.get_editor_property('static_mesh')
            components.append({'name':c.get_name(),'mesh':mesh.get_path_name() if mesh else None,
                'materials':[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())],
                'location':vector(c.get_editor_property('relative_location')),'scale':vector(c.get_editor_property('relative_scale3d')),
                'collision':str(c.get_collision_enabled()),'profile':str(c.get_collision_profile_name()),
                'visible':c.get_editor_property('visible'),'hidden':c.get_editor_property('hidden_in_game')})
        rows.append({'name':actor.get_name(),'label':actor.get_actor_label(),'class':actor.get_class().get_path_name(),
            'location':vector(actor.get_actor_location()),'rotation':[round(rotation.pitch,5),round(rotation.yaw,5),round(rotation.roll,5)],
            'scale':vector(actor.get_actor_scale3d()),'tags':sorted(str(t) for t in actor.tags),
            'components':sorted(components,key=lambda c:c['name'])})
    return sorted(rows,key=lambda a:a['name'])

world=unreal.EditorLoadingAndSavingUtils.load_map(LAYOUT['map']); assert world
before=state(); (AUDIT/'LevelBefore.json').write_text(json.dumps(before,ensure_ascii=False,indent=2),encoding='utf-8')
master=unreal.load_asset('/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps'); assert isinstance(master,unreal.Material)
variable='Interchange.FeatureFlags.Import.Enable'
old=unreal.SystemLibrary.get_console_variable_bool_value(variable)
unreal.SystemLibrary.execute_console_command(None,variable+' 0')
results=[]; target_paths={}
try:
    for group in PLAN['groups']:
        spec=importlib.util.spec_from_file_location('quality_'+group['group'],PROJECT/'Scripts'/group['helper'])
        helper=importlib.util.module_from_spec(spec); spec.loader.exec_module(helper)
        assert len(helper.MANIFEST['assets'])==group['count']
        for item in helper.MANIFEST['assets']:
            assert hashlib.sha256(Path(item['fbx']).read_bytes()).hexdigest()==item['fbx_sha256']
            helper.ensure_owned(helper.ROOT+'/Mesh/SM_Sobanggun_'+item['id'])
            helper.ensure_owned(helper.ROOT+'/Material/MI_Sobanggun_'+item['id'])
        helper.import_textures()
        instances=helper.make_instances(master)
        helper.import_meshes(instances)
        for item in helper.MANIFEST['assets']:
            path=helper.ROOT+'/Mesh/SM_Sobanggun_'+item['id']; mesh=unreal.load_asset(path)
            assert mesh.get_num_triangles(0)==item['triangles'],item['id']
            bounds=mesh.get_bounding_box(); size=bounds.max-bounds.min
            assert max(abs(a-b*100) for a,b in zip([size.x,size.y,size.z],item['dimensions_m']))<.1,(item['id'],size)
            body=mesh.get_editor_property('body_setup'); aggregate=body.get_editor_property('agg_geom')
            hulls=sum(len(aggregate.get_editor_property(field)) for field in ('sphere_elems','box_elems','sphyl_elems','convex_elems'))
            assert hulls==item['collision_hulls'],(item['id'],hulls,item['collision_hulls'])
            assert mesh.get_num_tex_coords(0)>=2 and mesh.get_material(0)==instances[item['id']],item['id']
            LIB.set_metadata_tag(mesh,'SobanggunQualityPass','20261207.V1'); helper.save(mesh)
            target_paths[path]=mesh
            results.append({'id':item['id'],'mesh':path,'triangles':item['triangles'],'collision_hulls':hulls,'pass':True})
        unreal.log('QUALITY_GROUP_IMPORTED '+group['group']+' '+str(group['count']))
    refreshed=0; used=set()
    for actor in EDITOR.get_all_level_actors():
        if LAYOUT['owner_tag'] not in {str(t) for t in actor.tags}: continue
        for c in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh=c.get_editor_property('static_mesh')
            path=mesh.get_path_name().split('.')[0] if mesh else ''
            if path in target_paths:
                c.set_static_mesh(None); c.set_static_mesh(target_paths[path])
                refreshed+=1; used.add(path)
    after=state()
    assert before==after,'기존 액터/배치/참조/충돌 설정이 달라졌습니다.'
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,LAYOUT['map'])
    report={'pass':True,'engine':unreal.SystemLibrary.get_engine_version(),'mesh_count':len(results),'map':LAYOUT['map'],
        'actor_count':len(after),'refreshed_mesh_components':refreshed,'unique_meshes_used_in_level':len(used),
        'layout_and_function_actor_state_preserved':True,'backup':PLAN['before'],'assets':results}
    assert len(results)==57
    (AUDIT/'ImportReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    (AUDIT/'LevelAfter.json').write_text(json.dumps(after,ensure_ascii=False,indent=2),encoding='utf-8')
    (ROOT/'ImportReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.log('QUALITY_REIMPORT_COMPLETE '+str(len(results))+' meshes; '+str(refreshed)+' level components refreshed')
finally:
    unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))
