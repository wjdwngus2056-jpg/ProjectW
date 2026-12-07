"""별도 숨긴 에디터의 메모리에서만 담장을 수정·촬영한다. 원본 레벨은 저장하지 않는다."""
import unreal,json,hashlib,importlib.util,traceback
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
map_file=P/'Content/Level/L_Prototype_FireStation.umap';original_sha=hashlib.sha256(map_file.read_bytes()).hexdigest()
state={'phase':'start','frames':0,'index':0,'pending':None,'camera':None}
views=[('wall-fixed-preview',(4200,2100,1400),(3500,1200,470),65),('concept-final-preview',(-15000,-500,6500),(300,0,400),24)]
def aim(i):
    name,eye,target,fov=views[i];c=state['camera'];r=unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*target))
    c.set_actor_location(unreal.Vector(*eye),False,False);c.set_actor_rotation(r,False);c.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view',float(fov))
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(*eye),r)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).set_level_viewport_fov(float(fov),unreal.Name('None'))
def tick(delta):
    try:
        state['frames']+=1
        if state['phase']=='start':
            if state['frames']<60:return
            world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
            if not world or world.get_name()!='L_Prototype_FireStation':world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
            spec=importlib.util.spec_from_file_location('wall_draft',str(P/'Scripts/FixFireStationUpperWall.py'));module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);module.fix_wall(save=False)
            E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);actors=list(E.get_all_level_actors());by_label={a.get_actor_label():a for a in actors}
            walls=[a for a in actors if a.get_actor_label().startswith(('SG_UpperRearWall','SG_UpperNorthWall','SG_UpperWallCorner'))];ignore=[a for a in actors if a not in walls]
            checks=[]
            for axis,values,fixed in [('rear',[1049,1050,1051,1125],3500),('north',[3349,3350,3351,3425],1200)]:
                for value in values:
                    a=unreal.Vector(fixed-150,value,460) if axis=='rear' else unreal.Vector(value,fixed-150,460)
                    b=unreal.Vector(fixed+150,value,460) if axis=='rear' else unreal.Vector(value,fixed+150,460)
                    hit=unreal.SystemLibrary.line_trace_single(world,a,b,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
                    # 정확히 일치하는 UCX 끝면의 선 질의는 부동소수점 오차로 빗나갈 수 있다.
                    # 같은 지점에서 작은 캡슐도 검사해 실제 통행을 막는 연결인지 확인한다.
                    capsule=unreal.SystemLibrary.capsule_trace_single(world,a,b,20.,45.,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
                    checks.append({'joint':axis,'coordinate_cm':value,'line_blocking':hit is not None,'capsule_blocking':capsule is not None});assert capsule is not None,checks[-1]
            state['checks']=checks;E.set_selected_level_actors([])
            state['camera']=E.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(0,0,2000));aim(0)
            unreal.SystemLibrary.execute_console_command(None,'Editor.AsyncAssetCompilationFinishAll')
            state['phase']='capture';state['frames']=0;return
        if state['frames']<45:return
        if state['pending'] is None:
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/('FireStation-'+views[state['index']][0]+'.png')),camera=state['camera'],force_game_view=True);return
        if not state['pending'].is_task_done():return
        state['index']+=1;state['pending']=None;state['frames']=0
        if state['index']<len(views):aim(state['index']);return
        assert hashlib.sha256(map_file.read_bytes()).hexdigest()==original_sha,'원본 레벨 파일을 변경하면 안 됩니다.'
        (OUT/'WallPreviewVerification.json').write_text(json.dumps({'pass':True,'main_map_saved':False,'original_map_sha256':original_sha,'joint_collision_samples':state['checks'],'views':[v[0] for v in views],'source':'actual Unreal Editor viewport in separate offscreen process'},ensure_ascii=False,indent=2),encoding='utf-8')
        unreal.unregister_slate_post_tick_callback(handle);unreal.log('WALL_PREVIEW_VERIFIED_WITHOUT_SAVING_MAIN_MAP');unreal.SystemLibrary.quit_editor()
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle);(OUT/'WallPreviewError.txt').write_text(traceback.format_exc(),encoding='utf-8');unreal.SystemLibrary.quit_editor();raise
handle=unreal.register_slate_post_tick_callback(tick)
