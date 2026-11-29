"""저장한 속성 스킬·가연성/확산·미션 에셋 연결만 읽는다. 시뮬레이션이나 완료 보고는 실행하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())


def defaults(path):
    return unreal.get_default_object(unreal.load_asset(path).generated_class())


controller = defaults('/Game/Core/Framework/PlayerController/BP_WPlayerController')
context = controller.get_editor_property('main_mapping_context')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
keys = {}
for role, expected in [('interaction_action', 'E'), ('basic_attack_action', 'LeftMouseButton'), ('special_attack_action', 'RightMouseButton')]:
    action = controller.get_editor_property(role)
    assigned = [str(m.get_editor_property('key').get_editor_property('key_name')) for m in mappings if m.get_editor_property('action') == action]
    assert assigned == [expected], (role, assigned)
    keys[role] = assigned
assert not unreal.EditorAssetLibrary.does_asset_exist('/Game/Input/InputAction/IA_W_Suppression')
assert all('Suppression' not in m.get_editor_property('action').get_name() for m in mappings if m.get_editor_property('action'))

player = defaults('/Game/Actors/Character/BP_PlayerCharacter')
skills = player.get_editor_property('skill_component')
basic = skills.get_editor_property('basic_ability_class')
special = skills.get_editor_property('special_ability_class')
assert basic.get_path_name().endswith('AS_Test_Bolt_C') and special.get_path_name().endswith('AS_PrototypeAreaPulse_C')
skill_defs = []
for cls in [basic, special]:
    cdo = unreal.get_default_object(cls)
    tags = cdo.get_editor_property('ability_tags').export_text()
    assert 'Skill.Element.Water' in tags
    assert cdo.get_editor_property('suppression_power') > 0
    assert cdo.get_editor_property('additional_ignition_probability') == 0
    skill_defs.append({'class': cls.get_path_name(), 'tags': tags, 'suppression': cdo.get_editor_property('suppression_power'),
                       'additional_ignition_probability': cdo.get_editor_property('additional_ignition_probability')})
# 볼트 계열 전체를 Water로 바꾸지 않았는지 확인한다. 물속성은 테스트 정의의 선택값이다.
assert 'Skill.Element.Water' not in unreal.get_default_object(unreal.WAbility_Bolt).get_editor_property('ability_tags').export_text()

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
expected_ids = ['RescueCitizen', 'DefeatThreat01', 'DefeatThreat02', 'DefeatThreat03']
assert len(rows) == 1 and rows[0]['RequiredObjectiveIds'] == expected_ids
assert rows[0]['ExtractionPointId'] == 'StationExit'
assert rows[0]['EntrySequence'] == 'None' and rows[0]['ReturnSequence'] == 'None'

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
objectives, surfaces, monsters, exits = [], [], [], []
for actor in actors:
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        objectives.append(str(objective.get_editor_property('objective_id')))
    if isinstance(actor, unreal.WFlameMonster):
        emitter = actor.get_component_by_class(unreal.WFireEmitterComponent)
        assert emitter and emitter.get_editor_property('additional_ignition_probability') == 0
        assert abs(emitter.get_editor_property('spread_settings').get_editor_property('ignition_probability') - 0.3) < 0.0001
        assert actor.get_editor_property('profile') == unreal.load_asset('/Game/AI/Prototype/DA_PrototypeMelee')
        assert actor.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class')
        monsters.append(actor.get_actor_label())
    fire = actor.get_component_by_class(unreal.WFireStateComponent)
    if fire:
        assert not objective, '가연성 오브젝트를 완료 목표로 집계하지 않음'
        assert fire.get_editor_property('maximum_burn_resistance') > 0
        assert fire.get_editor_property('reignition_delay') == 5
        assert 'Skill.Element.Water' in fire.get_editor_property('required_suppression_tag').export_text()
        body = actor.get_editor_property('body')
        # 사용자 Object Channel은 Python enum에서 숨겨져 있으므로 저장된 충돌 프로필을 확인한다.
        # 해당 채널의 명시적 Block은 WFireSource 생성자에 유지하며 실제 명중은 사용자 플레이에서 확인한다.
        assert str(body.get_collision_profile_name()) == 'BlockAll'
        assert actor.get_editor_property('flame_visual').get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
        assert actor.get_editor_property('ash_visual').get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
        surfaces.append({'actor': actor.get_actor_label(), 'ground': actor.get_editor_property('ground_tile'),
                         'resistance': fire.get_editor_property('maximum_burn_resistance'), 'starts_burning': fire.get_editor_property('starts_burning'),
                         'reignition_delay': fire.get_editor_property('reignition_delay')})
    if isinstance(actor, unreal.WMissionExtractionPoint):
        exits.append(str(actor.get_editor_property('extraction_id')))
assert sorted(objectives) == sorted(expected_ids)
assert len(surfaces) == 13 and sum(x['ground'] for x in surfaces) == 9, json.dumps({
    'surfaces': surfaces, 'tile_default': defaults('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFlammableTile').get_editor_property('ground_tile'),
    'flame_profile': str(defaults('/Game/Actors/AI/Prototype/BP_PrototypeFlameThreat').get_editor_property('profile'))}, ensure_ascii=False)
assert len(monsters) == 1 and exits == ['StationExit']
assert sum(x['starts_burning'] for x in surfaces) == 3
audit = {'input_keys': keys, 'skills': skill_defs, 'objectives': objectives, 'surfaces': surfaces, 'flame_monsters': monsters,
         'extraction_ids': exits, 'definition': rows, 'editor_build': 'passed', 'manual_play': 'pending user confirmation',
         'cooking_packaging': 'not run'}
(root / 'Saved/SkillFireReloadAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SkillFire read-only reload audit passed: Water effects, E interaction, four objectives, thirteen flammable surfaces and flame monster')
