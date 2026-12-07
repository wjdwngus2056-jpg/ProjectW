"""별도 오프스크린 편집기에서 전후 화면과 저장본을 확인한 뒤 종료한다."""
import unreal,json,traceback,importlib.util,runpy
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);UE=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem);LE=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);world=UE.get_editor_world();assert world.get_name()=='L_Prototype_FireStation'
E.set_selected_level_actors([]);camera=next(a for a in E.get_all_level_actors() if a.get_actor_label()=='SG_ConceptComparisonCamera')
views=[('before-ground',(-1200,-600,800),(-350,0,130),65),('before-edge',(-1100,200,730),(150,800,240),70),('before-overview',(-3900,-4100,3300),(500,0,220),90),
       ('after-ground',(-1200,-600,800),(-350,0,130),65),('after-edge',(-1100,200,730),(150,800,240),70),('after-overview',(-3900,-4100,3300),(500,0,220),90),
       ('after-stairs',(-900,-1100,850),(650,0,320),75),('after-hero',(-13000,-400,6000),(100,0,420),22)]
first=3 if all((OUT/(v[0]+'.png')).exists() for v in views[:3]) else 0
state={'view':first,'frames':0,'pending':None,'applied':False,'busy':False,'registered':True}
unreal.SystemLibrary.execute_console_command(world,'t.IdleWhenNotForeground 0')
def aim(index):
    name,eye,target,fov=views[index];eye=unreal.Vector(*eye);rotation=unreal.MathLibrary.find_look_at_rotation(eye,unreal.Vector(*target));camera.set_actor_location(eye,False,False);camera.set_actor_rotation(rotation,False);camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view',float(fov));UE.set_level_viewport_camera_info(eye,rotation);LE.set_level_viewport_fov(float(fov),unreal.Name('None'))
def tick(delta):
    if state['busy']:return
    state['busy']=True
    try:
        state['frames']+=1
        if state['view']==3 and not state['applied']:
            spec=importlib.util.spec_from_file_location('anime_terrain',P/'Scripts/ApplyFireStationAnimeTerrain.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);resources=module.prepare();unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll');module.apply(*resources);unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll');state['applied']=True;state['frames']=0;return
        if state['frames']<90:return
        if state['pending'] is None:
            if state['view']==3:assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation')
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/(views[state['view']][0]+'.png')),camera=camera,force_game_view=True);return
        if not state['pending'].is_task_done():return
        state['view']+=1;state['frames']=0;state['pending']=None
        if state['view']<len(views):aim(state['view']);return
        aim(7);assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation');unreal.unregister_slate_post_tick_callback(handle);state['registered']=False
        runpy.run_path(str(P/'Scripts/InspectFireStationAnimeTerrain.py'),run_name='__main__')
        (OUT/'CaptureReport.json').write_text(json.dumps({'pass':True,'source':'actual Unreal Editor viewport','same_camera_comparison':True,'views':[v[0] for v in views],'lighting_changed':False,'automated_gameplay':False},indent=2),encoding='utf-8');unreal.log('ANIME_TERRACE_REVIEW_READY');unreal.SystemLibrary.quit_editor()
        if (OUT/'EditorError.txt').exists() and not (OUT/'FirstAttemptError.txt').exists():(OUT/'EditorError.txt').rename(OUT/'FirstAttemptError.txt')
    except Exception:
        if state['registered']:unreal.unregister_slate_post_tick_callback(handle);state['registered']=False
        (OUT/'EditorError.txt').write_text(traceback.format_exc(),encoding='utf-8');unreal.log_error(traceback.format_exc());unreal.SystemLibrary.quit_editor()
    finally:state['busy']=False
aim(first);handle=unreal.register_slate_post_tick_callback(tick)
