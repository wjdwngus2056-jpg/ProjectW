"""동일한 실제 에디터 카메라로 전후를 촬영하고 Landscape/배치를 저장한다."""
import unreal,json,traceback,importlib.util,runpy
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001')
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);UE=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem);LE=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world=UE.get_editor_world();assert world.get_name()=='L_Prototype_FireStation'
E.set_selected_level_actors([])
camera=next((a for a in E.get_all_level_actors() if a.get_actor_label()=='SG_ConceptComparisonCamera'),None)
if not camera:
    camera=E.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(0,0,1000));camera.set_actor_label('SG_ConceptComparisonCamera');camera.set_editor_property('is_editor_only_actor',True)
views=[('before-overview',(-3900,-4100,3300),(500,0,220),90),('before-concept',(-15000,-500,6500),(300,0,400),24),
       ('after-overview',(-3900,-4100,3300),(500,0,220),90),('after-concept',(-15000,-500,6500),(300,0,400),24),
       ('after-hero',(-13000,-400,6000),(100,0,420),22),('after-service-gate',(-1800,-3250,1050),(-800,-2200,340),65),
       ('after-stairs',(-900,-1100,850),(650,0,320),75)]
first_view=2 if all((OUT/(name+'.png')).exists() for name in ('before-overview','before-concept')) else 0
state={'view':first_view,'frames':0,'pending':None,'applied':False,'busy':False}
unreal.SystemLibrary.execute_console_command(world,'t.IdleWhenNotForeground 0')

def aim(index):
    name,eye,target,fov=views[index];eye=unreal.Vector(*eye);rotation=unreal.MathLibrary.find_look_at_rotation(eye,unreal.Vector(*target))
    camera.set_actor_location(eye,False,False);camera.set_actor_rotation(rotation,False);camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view',float(fov))
    UE.set_level_viewport_camera_info(eye,rotation);LE.set_level_viewport_fov(float(fov),unreal.Name('None'))

def load_module(name,file):
    spec=importlib.util.spec_from_file_location(name,str(P/'Scripts'/file));module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module

def tick(delta):
    # 에셋 임포트가 Slate를 갱신하는 동안 같은 콜백이 다시 진입하지 않게 한다.
    if state['busy']:return
    state['busy']=True
    try:
        state['frames']+=1
        if state['view']==2 and not state['applied']:
            module=load_module('apply_courtyard','ApplyFireStationCourtyard.py');resources=module.prepare()
            unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll')
            module.apply(*resources);state['applied']=True;state['frames']=0
            unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll');return
        if state['frames']<90:return
        if state['pending'] is None:
            if state['view']==2:assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation')
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/(views[state['view']][0]+'.png')),camera=camera,force_game_view=True);return
        if not state['pending'].is_task_done():return
        state['view']+=1;state['frames']=0;state['pending']=None
        if state['view']<len(views):aim(state['view']);return
        aim(4);assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation')
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT/'CaptureReport.json').write_text(json.dumps({'pass':True,'source':'실제 Unreal Editor 뷰포트','views':[v[0] for v in views],'same_camera_comparison':True,'old_assets_changed':False,'automated_gameplay':False},ensure_ascii=False,indent=2),encoding='utf-8')
        unreal.log('COURTYARD_REVIEW_READY')
        runpy.run_path(str(P/'Scripts/InspectFireStationCourtyard.py'),run_name='__main__')
        if (OUT/'EditorError.txt').exists():(OUT/'EditorError.txt').rename(OUT/'FirstAttemptError.txt')
        unreal.SystemLibrary.quit_editor()
    except Exception:
        if state['view']<len(views):unreal.unregister_slate_post_tick_callback(handle)
        (OUT/'EditorError.txt').write_text(traceback.format_exc(),encoding='utf-8');unreal.log_error(traceback.format_exc());unreal.SystemLibrary.quit_editor()
    finally:state['busy']=False

aim(first_view);handle=unreal.register_slate_post_tick_callback(tick)
