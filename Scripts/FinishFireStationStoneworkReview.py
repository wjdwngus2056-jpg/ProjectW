"""추가 담장 수정을 적용하고 최종 컨셉 구도/접합부 화면을 촬영한다."""
import unreal,importlib.util,json,traceback
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
spec=importlib.util.spec_from_file_location('fix_upper_wall',str(P/'Scripts/FixFireStationUpperWall.py'));module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);module.fix_wall()
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);E.set_selected_level_actors([])
camera=next(a for a in E.get_all_level_actors() if a.get_actor_label()=='SG_ConceptComparisonCamera')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=list(E.get_all_level_actors());walls=[a for a in actors if a.get_actor_label().startswith(('SG_UpperRearWall','SG_UpperNorthWall','SG_UpperWallCorner'))];ignore=[a for a in actors if a not in walls]
joint_checks=[]
for axis,values,fixed in [('rear',[1049,1050,1051,1125],3500),('north',[3349,3350,3351,3425],1200)]:
    for value in values:
        a=unreal.Vector(fixed-150,value,460) if axis=='rear' else unreal.Vector(value,fixed-150,460)
        b=unreal.Vector(fixed+150,value,460) if axis=='rear' else unreal.Vector(value,fixed+150,460)
        hit=unreal.SystemLibrary.capsule_trace_single(world,a,b,20.,45.,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
        joint_checks.append({'joint':axis,'coordinate_cm':value,'capsule_blocking':hit is not None});assert hit is not None,joint_checks[-1]
views=[('final-concept',(-15000,-500,6500),(300,0,400),24),('wall-joint',(4200,2100,1400),(3500,1200,470),65),('final-overview',(-3900,-4100,3300),(500,0,220),90)]
state={'view':0,'frames':0,'pending':None}
def aim(index):
    name,eye,target,fov=views[index];rotation=unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*target))
    camera.set_actor_location(unreal.Vector(*eye),False,False);camera.set_actor_rotation(rotation,False);camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view',float(fov))
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(*eye),rotation)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).set_level_viewport_fov(float(fov),unreal.Name('None'))
def tick(delta):
    try:
        state['frames']+=1
        if state['frames']<45:return
        if state['pending'] is None:
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/('FireStation-'+views[state['view']][0]+'.png')),camera=camera,force_game_view=True);return
        if not state['pending'].is_task_done():return
        state['view']+=1;state['frames']=0;state['pending']=None
        if state['view']<len(views):aim(state['view']);return
        aim(0);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation')
        unreal.unregister_slate_post_tick_callback(handle);(OUT/'FinalCaptureReport.json').write_text(json.dumps({'pass':True,'views':[v[0] for v in views],'source':'actual Unreal Editor viewport','lighting_changed':False,'wall_joint_collision':joint_checks},indent=2),encoding='utf-8');unreal.log('STONEWORK_FINAL_VIEWS_CAPTURED')
        # 사용자 조작용 플레이 한 번만 요청한다. 자동 이동/입력은 수행하지 않는다.
        verification=OUT/'Verification.json'
        if verification.exists() and json.loads(verification.read_text(encoding='utf-8')).get('pass'):
            unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
            unreal.log('STONEWORK_MANUAL_PLAY_REQUESTED_ONCE')
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle);(OUT/'FinalEditorError.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
aim(0);handle=unreal.register_slate_post_tick_callback(tick)
