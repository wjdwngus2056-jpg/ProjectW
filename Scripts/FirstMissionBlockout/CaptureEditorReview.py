"""플레이 없이 실제 에디터 뷰포트를 기존 플레이어 카메라 각도/거리/FOV로 촬영한다. 맵은 저장하지 않는다."""
import json
import traceback
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved/FirstMissionReview'
OUT.mkdir(parents=True, exist_ok=True)
E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
U = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
L = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
E.set_selected_level_actors([])
player_class = unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C')
cdo = unreal.get_default_object(player_class)
arm = cdo.get_component_by_class(unreal.SpringArmComponent)
rotation = arm.get_editor_property('relative_rotation')
distance = arm.get_editor_property('target_arm_length')
fov = cdo.get_component_by_class(unreal.CameraComponent).get_editor_property('field_of_view')
arm_offset = arm.get_editor_property('relative_location')
camera = E.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 1000))
camera.set_editor_property('is_editor_only_actor', True)
camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view', fov)
player = E.spawn_actor_from_class(player_class, unreal.Vector(-1770, -700, 96))
views = [('01-entry', (-1770, -700, 96)), ('02-fire-choice', (-1180, -700, 96)),
         ('03-detour-corner', (-1270, 570, 96)), ('04-rescue', (250, -650, 96)),
         ('05-courtyard-corner', (500, -250, 96)), ('06-overview', None)]
state = {'view': 0, 'frames': 0, 'pending': None, 'busy': False}
unreal.SystemLibrary.execute_console_command(world, 't.IdleWhenNotForeground 0')
unreal.SystemLibrary.execute_console_command(world, 'Editor.AsyncAssetCompilationFinishAll')


def aim(index):
    position = views[index][1]
    if position:
        target = unreal.Vector(*position)
        eye = target + arm_offset - unreal.MathLibrary.get_forward_vector(rotation) * distance
        rot = rotation
        player.set_actor_location(target, False, False)
        player.set_actor_hidden_in_game(False)
        view_fov = fov
    else:
        eye = unreal.Vector(-3300, 3500, 4200)
        rot = unreal.MathLibrary.find_look_at_rotation(eye, unreal.Vector(-100, 100, 0))
        view_fov = 65.0
    camera.set_actor_location(eye, False, False)
    camera.set_actor_rotation(rot, False)
    camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view', view_fov)
    U.set_level_viewport_camera_info(eye, rot)
    L.set_level_viewport_fov(view_fov, unreal.Name('None'))


def tick(delta):
    if state['busy']:
        return
    state['busy'] = True
    try:
        state['frames'] += 1
        if state['frames'] < 90:
            return
        if state['pending'] is None:
            state['pending'] = unreal.AutomationLibrary.take_high_res_screenshot(1600, 1000,
                str(OUT / (views[state['view']][0] + '.png')), camera=camera, force_game_view=True)
            return
        if not state['pending'].is_task_done():
            return
        state['view'] += 1
        state['frames'] = 0
        state['pending'] = None
        if state['view'] < len(views):
            aim(state['view'])
            return
        unreal.unregister_slate_post_tick_callback(handle)
        E.destroy_actor(player)
        E.destroy_actor(camera)
        # 검토용 임시 Actor와 시점을 저장하지 않고 원래 저장본을 다시 연다.
        unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
        (OUT / 'CaptureReport.json').write_text(json.dumps({'pass': True, 'gameplay_executed': False,
            'camera_arm_cm': distance,
            'camera_rotation': {'pitch': rotation.pitch, 'yaw': rotation.yaw, 'roll': rotation.roll}, 'camera_fov': fov,
            'views': [v[0] for v in views]}, ensure_ascii=False, indent=2), encoding='utf-8')
        unreal.log('FIRST_MISSION_EDITOR_REVIEW_READY')
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT / 'Error.txt').write_text(traceback.format_exc(), encoding='utf-8')
        unreal.log_error(traceback.format_exc())
    finally:
        state['busy'] = False


aim(0)
handle = unreal.register_slate_post_tick_callback(tick)
