"""두 시드의 마당/골목·관문을 실제 에디터 렌더로 비교한다. 플레이/맵 저장 없음."""
import json
from pathlib import Path
import traceback
import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved/LayoutRulesReview'
OUT.mkdir(parents=True, exist_ok=True)
E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
U = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
L = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
rules = next(a for a in E.get_all_level_actors() if a.get_actor_label() == 'FM_LayoutRules')
report = json.loads((ROOT / 'Docs/FirstMissionBlockout/LayoutRulesReview.json').read_text(encoding='utf-8'))
seeds = list(map(int, report['navigation']))[:2]
assert len(seeds) == 2
E.set_selected_level_actors([])
camera = E.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 2500))
camera.set_editor_property('is_editor_only_actor', True)
camera.get_component_by_class(unreal.CameraComponent).set_editor_property('field_of_view', 65)
views = [('01-compound-seed-'+str(seeds[0]),seeds[0],False),('02-compound-seed-'+str(seeds[1]),seeds[1],False),
         ('03-inner-gate',seeds[1],True)]
state = {'index':0,'frames':0,'pending':None,'busy':False}

def aim():
    name, seed, close = views[state['index']]
    assert rules.generate_layout(seed) and rules.finish_editor_decoration()
    center = rules.get_editor_property('yard_center')
    gate = rules.get_editor_property('gate_center')
    inward = rules.get_editor_property('gate_inward')
    perimeter = list(rules.get_editor_property('perimeter'))
    middle = unreal.Vector((min(p.x for p in perimeter)+max(p.x for p in perimeter))*0.5,
                          (min(p.y for p in perimeter)+max(p.y for p in perimeter))*0.5,100)
    target = gate + unreal.Vector(0,0,150) if close else middle
    eye = gate - inward * 1050 + unreal.Vector(-350,-350,800) if close else middle + unreal.Vector(-4000,-4500,5000)
    rotation = unreal.MathLibrary.find_look_at_rotation(eye,target)
    camera.set_actor_location(eye,False,False)
    camera.set_actor_rotation(rotation,False)
    U.set_level_viewport_camera_info(eye,rotation)
    L.set_level_viewport_fov(65,unreal.Name('None'))

def tick(delta):
    if state['busy']:
        return
    state['busy'] = True
    try:
        state['frames'] += 1
        if state['frames'] < 100:
            return
        if state['pending'] is None:
            state['pending'] = unreal.AutomationLibrary.take_high_res_screenshot(1600,1000,
                str(OUT/(views[state['index']][0]+'.png')),camera=camera,force_game_view=True)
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
        (OUT/'CaptureReport.json').write_text(json.dumps({'pass':True,'gameplay_executed':False,'views':views},indent=2),encoding='utf-8')
        unreal.log('FIRST_MISSION_LAYOUT_RULES_RENDERS_READY')
        unreal.SystemLibrary.quit_editor()
    except Exception:
        unreal.unregister_slate_post_tick_callback(handle)
        (OUT/'Error.txt').write_text(traceback.format_exc(),encoding='utf-8')
        unreal.log_error(traceback.format_exc())
        unreal.SystemLibrary.quit_editor()
    finally:
        state['busy'] = False

unreal.SystemLibrary.execute_console_command(world,'t.IdleWhenNotForeground 0')
unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll')
aim()
handle = unreal.register_slate_post_tick_callback(tick)
