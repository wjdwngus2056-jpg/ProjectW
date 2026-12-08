"""실제 미션의 모듈 건물 외형을 에디터 렌더로 검토한다. 게임 플레이/목표 완료/맵 저장 없음."""
import json
from pathlib import Path
import traceback
import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved/ModularBuildingReview'
OUT.mkdir(parents=True, exist_ok=True)
E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
U = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
L = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
assert world
E.set_selected_level_actors([])
camera = E.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 2000))
camera.set_editor_property('is_editor_only_actor', True)
camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view', 65)
views = [
    ('01-overview', (-2900, 3100, 3300), (-100, 100, 100)),
    ('02-courtyard-house', (-2000, -1900, 1500), (-625, 20, 210)),
    ('03-porch-store', (0, -450, 1250), (1430, 1000, 210)),
    ('04-compact-warehouse', (100, 500, 1200), (1250, -890, 200)),
]
state = {'index': 0, 'frames': 0, 'pending': None, 'busy': False}


def aim():
    name, eye, target = views[state['index']]
    position = unreal.Vector(*eye)
    rotation = unreal.MathLibrary.find_look_at_rotation(position, unreal.Vector(*target))
    camera.set_actor_location(position, False, False)
    camera.set_actor_rotation(rotation, False)
    U.set_level_viewport_camera_info(position, rotation)
    L.set_level_viewport_fov(65, unreal.Name('None'))


def tick(delta):
    if state['busy']:
        return
    state['busy'] = True
    try:
        state['frames'] += 1
        if state['frames'] < 100:
            return
        if state['pending'] is None:
            state['pending'] = unreal.AutomationLibrary.take_high_res_screenshot(
                1600, 1000, str(OUT / (views[state['index']][0] + '.png')),
                camera=camera, force_game_view=True)
            return
        if not state['pending'].is_task_done():
            return
        state['index'] += 1
        state['frames'] = 0
        state['pending'] = None
        if state['index'] < len(views):
            aim()
            return
        unreal.unregister_slate_post_tick_callback(handle)
        assert E.destroy_actor(camera)
        (OUT / 'CaptureReport.json').write_text(json.dumps(
            {'pass': True, 'gameplay_executed': False, 'views': [v[0] for v in views]}, indent=2), encoding='utf-8')
        unreal.log('FIRST_MISSION_MODULAR_BUILDING_RENDERS_READY')
        unreal.SystemLibrary.quit_editor()
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT / 'Error.txt').write_text(traceback.format_exc(), encoding='utf-8')
        unreal.log_error(traceback.format_exc())
        unreal.SystemLibrary.quit_editor()
    finally:
        state['busy'] = False


unreal.SystemLibrary.execute_console_command(world, 't.IdleWhenNotForeground 0')
unreal.SystemLibrary.execute_console_command(world, 'Editor.AsyncAssetCompilationFinishAll')
aim()
handle = unreal.register_slate_post_tick_callback(tick)

