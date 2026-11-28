"""저장한 프로토타입 콘텐츠의 읽기 전용 연결 확인. 게임 플레이/피해/목표 완료는 실행하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
audit = {}
for role in ['Melee', 'Follower']:
    tree = unreal.load_asset(f'/Game/AI/Prototype/BT_Prototype{role}')
    profile = unreal.load_asset(f'/Game/AI/Prototype/DA_Prototype{role}')
    children = tree.get_editor_property('root_node').get_editor_property('children')
    actions = [str(child.get_editor_property('child_task').get_editor_property('action')) for child in children]
    assert profile.get_editor_property('behavior_tree') == tree
    audit[role] = {'tree': tree.get_path_name(), 'actions': actions,
        'team': profile.get_editor_property('team_id'), 'hostiles': list(profile.get_editor_property('hostile_team_ids'))}

def defaults(path):
    return unreal.get_default_object(unreal.load_asset(path).generated_class())

player = defaults('/Game/Actors/Character/BP_PlayerCharacter')
skills = player.get_editor_property('skill_component')
basic = skills.get_editor_property('basic_ability_class')
special = skills.get_editor_property('special_ability_class')
assert basic.get_path_name().endswith('AS_Test_Bolt_C')
assert special.get_path_name().endswith('AS_PrototypeAreaPulse_C')
controller = defaults('/Game/Core/Framework/PlayerController/BP_WPlayerController')
action = controller.get_editor_property('special_attack_action')
context = controller.get_editor_property('main_mapping_context')
mappings = [m for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.get_editor_property('action') == action]
assert len(mappings) == 1 and str(mappings[0].get_editor_property('key').get_editor_property('key_name')) == 'RightMouseButton'
audit['player'] = {'basic': basic.get_path_name(), 'special': special.get_path_name(), 'right_click_mappings': len(mappings)}

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
objectives = []
agents = []
for actor in actors:
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        objectives.append({'id': str(objective.get_editor_property('objective_id')),
            'requires': [str(x) for x in objective.get_editor_property('prerequisite_objective_ids')]})
    if isinstance(actor, unreal.WAICharacter):
        skill = actor.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class')
        assert skill and skill.get_path_name().endswith('AS_PrototypeMelee_C')
        agents.append({'actor': actor.get_actor_label(), 'controller': actor.get_editor_property('ai_controller_class').get_path_name(),
            'profile': actor.get_editor_property('profile').get_path_name(), 'skill': skill.get_path_name()})
assert len(agents) == 4 and len(objectives) == 4
assert len(set(x['id'] for x in objectives)) == 4
assert len(set(x['controller'] for x in agents)) == 1
assert all(x['requires'] == ['RescueCitizen'] for x in objectives if x['id'].startswith('DefeatThreat'))
path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, unreal.Vector(1050, 0, 92), unreal.Vector(300, 0, 92))
assert path and path.is_valid() and not path.is_partial() and len(path.path_points) >= 3
audit.update(objectives=objectives, agents=agents, nav_path_points=[{'x':p.x, 'y':p.y, 'z':p.z} for p in path.path_points], manual_play='pending')
(root / 'Saved/CombatObjectiveReloadAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('CombatObjective read-only reload audit passed: saved shared controller, role policies, skills, input, unique objectives and obstacle path')
