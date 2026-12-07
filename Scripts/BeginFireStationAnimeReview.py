"""사용자 확인용 플레이를 한 번 열고 입력 없이 현재 화면만 촬영한다."""
import unreal,json,traceback
from pathlib import Path
OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')
assert json.loads((OUT/'Verification.json').read_text(encoding='utf-8'))['pass']
assert unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_name()=='L_Prototype_FireStation'
state={'frames':0,'started':False,'pending':None}
def tick(delta):
    try:
        state['frames']+=1
        if state['frames']<90:return
        if not state['started']:
            state['started']=True;state['frames']=0
            unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
            (OUT/'ManualPlay.json').write_text(json.dumps({'requested_once':True,'automated_input':False,'map':'/Game/Level/L_Prototype_FireStation'},indent=2),encoding='utf-8');unreal.log('ANIME_TERRACE_MANUAL_PLAY_REQUESTED_ONCE');return
        if state['pending'] is None:
            state['pending']=unreal.AutomationLibrary.take_high_res_screenshot(1800,1200,str(OUT/'play-view.png'),force_game_view=True);return
        if state['pending'].is_task_done():unreal.unregister_slate_post_tick_callback(handle);unreal.log('ANIME_TERRACE_PLAY_VIEW_CAPTURED')
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle);(OUT/'ManualError.txt').write_text(traceback.format_exc(),encoding='utf-8');unreal.log_error(traceback.format_exc())
handle=unreal.register_slate_post_tick_callback(tick)
