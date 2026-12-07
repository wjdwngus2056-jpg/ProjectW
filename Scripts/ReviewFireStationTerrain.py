"""실제 에디터 뷰포트의 조명 이력이 쌓인 뒤 새 지형 배치를 촬영한다."""
import unreal,json,time
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
task=unreal.AssetImportTask()
for k,v in {'filename':str(OUT/'T_FS_TerrainMacro.png'),'destination_path':'/Game/Assets/SobanggunEnvironment/FireStationTerrain/Texture','destination_name':'T_FS_TerrainMacro','automated':True,'replace_existing':True,'save':True}.items():task.set_editor_property(k,v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
macro=unreal.load_asset('/Game/Assets/SobanggunEnvironment/FireStationTerrain/Texture/T_FS_TerrainMacro')
macro.set_editor_property('srgb',True);macro.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);macro.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
unreal.EditorAssetLibrary.save_loaded_asset(macro)
unreal.SystemLibrary.execute_console_command(None,'Editor.AsyncAssetCompilationFinishAll')
unreal.SystemLibrary.execute_console_command(None,'t.IdleWhenNotForeground 0')
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);editor.set_selected_level_actors([])
viewport=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
views=[('overview',(-3900,-4100,3300),(500,0,220)),('arrival',(-3350,-1050,450),(1800,-150,650)),('courtyard',(-800,-1100,650),(2400,-50,730))]
review_state={'view':0,'frames':0,'pending':None}
def camera(index):
    name,eye,focus=views[index]
    viewport.set_level_viewport_camera_info(unreal.Vector(*eye),unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*focus)))
camera(0)
def review_tick(delta):
    try:
        review_state['frames']+=1
        if review_state['frames']<40:return
        if review_state['pending'] is None:
            name,eye,focus=views[review_state['view']]
            review_state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/('FireStation-landscape-'+name+'.png')),force_game_view=True)
            return
        if not review_state['pending'].is_task_done():return
        review_state['view']+=1;review_state['frames']=0;review_state['pending']=None
        if review_state['view']>=len(views):
            unreal.unregister_slate_post_tick_callback(review_handle)
            camera(0)
            (OUT/'CaptureReport.json').write_text(json.dumps({'pass':True,'source':'실제 Unreal Editor viewport','views':[v[0] for v in views],'automated_gameplay':False},ensure_ascii=False,indent=2),encoding='utf-8')
            unreal.log('FIRESTATION_LANDSCAPE_REVIEW_CAPTURED');return
        camera(review_state['view'])
    except Exception:
        unreal.unregister_slate_post_tick_callback(review_handle);raise
review_handle=unreal.register_slate_post_tick_callback(review_tick)
