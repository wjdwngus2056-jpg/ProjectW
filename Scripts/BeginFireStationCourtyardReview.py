"""저장본 확인 후 사용자가 직접 조작할 플레이를 한 번 요청한다."""
import unreal,json
from pathlib import Path
OUT=Path('D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001')
assert json.loads((OUT/'Verification.json').read_text(encoding='utf-8'))['pass']
assert unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_name()=='L_Prototype_FireStation'
state={'frames':0}
def tick(delta):
    state['frames']+=1
    if state['frames']<90:return
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
    (OUT/'ManualPlay.json').write_text(json.dumps({'requested_once':True,'automated_input':False,'map':'/Game/Level/L_Prototype_FireStation'},indent=2),encoding='utf-8')
    unreal.log('COURTYARD_MANUAL_PLAY_REQUESTED_ONCE')
handle=unreal.register_slate_post_tick_callback(tick)
