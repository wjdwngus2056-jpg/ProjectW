"""에디터 시작 시 동일 카메라의 변경 전/후를 촬영하고 석재 보강을 적용한다."""
import unreal,json,importlib.util,time,traceback
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
state={'phase':'start','frames':0,'view':0,'pending':None,'camera':None}
views=[('overview',(-3900,-4100,3300),(500,0,220),90),('concept',(-12500,-500,8200),(400,0,350),25),('courtyard',(-800,-1100,650),(2400,-50,730),75)]
def setup_camera(index):
    name,eye,focus,fov=views[index];camera=state['camera']
    camera.set_actor_location(unreal.Vector(*eye),False,False);rotation=unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*focus));camera.set_actor_rotation(rotation,False)
    camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view',float(fov))
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(*eye),rotation)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).set_level_viewport_fov(float(fov),unreal.Name('None'))
def tick(delta):
    try:
        state['frames']+=1
        if state['phase']=='start':
            if state['frames']<60:return
            world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
            if not world or world.get_name()!='L_Prototype_FireStation':world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
            editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);editor.set_selected_level_actors([])
            cams=[a for a in editor.get_all_level_actors() if a.get_actor_label()=='SG_ConceptComparisonCamera']
            camera=cams[0] if cams else editor.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(0,0,2000))
            camera.set_actor_label('SG_ConceptComparisonCamera');camera.set_folder_path('Gwancheong/09_Review');camera.tags=[unreal.Name('Sobanggun.FireStation.ReviewCamera.V1')]
            camera.set_editor_property('is_editor_only_actor',True);camera.set_actor_hidden_in_game(True)
            state['camera']=camera;state['phase']='before';state['frames']=0;setup_camera(0)
            unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0')
            unreal.SystemLibrary.execute_console_command(None,'Editor.AsyncAssetCompilationFinishAll')
            return
        if state['frames']<45:return
        if state['pending'] is None:
            name=views[state['view']][0]
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/('FireStation-'+state['phase']+'-'+name+'.png')),camera=state['camera'],force_game_view=True)
            return
        if not state['pending'].is_task_done():return
        state['pending']=None;state['frames']=0;state['view']+=1
        if state['view']<len(views):setup_camera(state['view']);return
        if state['phase']=='before':
            # 비교 카메라는 최종 컨셉 구도로 저장한 뒤 기존 액터를 보존하는 적용기만 호출한다.
            setup_camera(1)
            spec=importlib.util.spec_from_file_location('apply_stonework',str(P/'Scripts/ApplyFireStationStonework.py'))
            module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);module.apply_stonework()
            unreal.SystemLibrary.execute_console_command(None,'Editor.AsyncAssetCompilationFinishAll')
            state['phase']='after';state['view']=0;state['frames']=0;setup_camera(0);return
        setup_camera(1)
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/Level/L_Prototype_FireStation')
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT/'CaptureReport.json').write_text(json.dumps({'pass':True,'source':'실제 Unreal Editor viewport','same_camera_before_after':True,'views':[v[0] for v in views],'lighting_changed':False,'automated_gameplay':False},ensure_ascii=False,indent=2),encoding='utf-8')
        unreal.log('STONEWORK_BEFORE_AFTER_CAPTURED')
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT/'EditorError.txt').write_text(traceback.format_exc(),encoding='utf-8');raise
handle=unreal.register_slate_post_tick_callback(tick)
unreal.log('STONEWORK_REVIEW_REGISTERED')
