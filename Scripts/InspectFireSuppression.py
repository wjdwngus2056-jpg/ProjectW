"""저장 콘텐츠의 읽기 전용 연결 확인. 플레이·목표 완료·진압을 실행하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
controller = unreal.get_default_object(unreal.load_asset('/Game/Core/Framework/PlayerController/BP_WPlayerController').generated_class())
context = controller.get_editor_property('main_mapping_context')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
keys = {}
for role, expected in [('interaction_action', 'F'), ('suppression_action', 'E'), ('basic_attack_action', 'LeftMouseButton'), ('special_attack_action', 'RightMouseButton')]:
    action = controller.get_editor_property(role)
    assigned = [str(m.get_editor_property('key').get_editor_property('key_name')) for m in mappings if m.get_editor_property('action') == action]
    assert assigned == [expected], (role, assigned)
    keys[role] = assigned
assert not controller.get_editor_property('suppression_action').get_editor_property('triggers')

player = unreal.get_default_object(unreal.load_asset('/Game/Actors/Character/BP_PlayerCharacter').generated_class())
skills = player.get_editor_property('skill_component')
assert skills.get_editor_property('basic_ability_class').get_path_name().endswith('AS_Test_Bolt_C')
assert skills.get_editor_property('special_ability_class').get_path_name().endswith('AS_PrototypeAreaPulse_C')
tool = player.get_editor_property('suppression_tool')
assert tool and tool.get_editor_property('range') == 650 and tool.get_editor_property('suppression_per_second') == 25

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
assert len(rows) == 1 and len(rows[0]['RequiredObjectiveIds']) == 7
assert rows[0]['ExtractionPointId'] == 'StationExit'
assert rows[0]['EntrySequence'] == 'None' and rows[0]['ReturnSequence'] == 'None'

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
objectives, fires, exits = [], [], []
for actor in actors:
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        objectives.append({'id': str(objective.get_editor_property('objective_id')),
                           'requires': [str(x) for x in objective.get_editor_property('prerequisite_objective_ids')]})
    if isinstance(actor, unreal.WFireSource):
        fire_state = actor.get_component_by_class(unreal.WFireStateComponent)
        assert fire_state.get_editor_property('maximum_intensity') == 100
        assert actor.get_editor_property('body').get_material(0).get_path_name().endswith('M_TestFire.M_TestFire')
        fires.append(actor.get_actor_label())
    if isinstance(actor, unreal.WMissionExtractionPoint):
        assert str(actor.get_editor_property('extraction_id')) == 'StationExit'
        exits.append(actor.get_actor_label())
assert len(fires) == 3 and len(exits) == 1 and len(objectives) == 7
assert set(x['id'] for x in objectives) == set(rows[0]['RequiredObjectiveIds'])
assert all(x['requires'] == ['DefeatThreat01', 'DefeatThreat02', 'DefeatThreat03'] for x in objectives if x['id'].startswith('SuppressFire'))
assert all(x['requires'] == ['RescueCitizen'] for x in objectives if x['id'].startswith('DefeatThreat'))
audit = {'input_keys': keys, 'objectives': objectives, 'fires': fires, 'exits': exits,
         'definition': rows, 'manual_play': 'pending: user verifies one editor play window',
         'editor_build': 'passed', 'cooking_packaging': 'not run'}
(root / 'Saved/FireSuppressionReloadAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('FireSuppression read-only reload audit passed: saved input, tools, objectives, prerequisites, fires and extraction')
