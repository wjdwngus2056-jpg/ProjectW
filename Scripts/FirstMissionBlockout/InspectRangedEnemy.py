"""다시 로드한 정의와 기존 목표·시드 참조를 검사한다. 플레이·자동 전투·저장은 하지 않는다."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
audit = {'gameplay_executed': False, 'manual_play': 'pending', 'checks': {}}
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
actors = editor.get_all_level_actors()
by_label = {a.get_actor_label(): a for a in actors}
mission = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = {r['Name']: r for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(mission))}
first = rows['Mission_FirstCourtyard']
objectives = {}
for actor in actors:
    obj = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if obj:
        objective_id = str(obj.get_editor_property('objective_id'))
        assert objective_id not in objectives
        assert not obj.get_editor_property('prerequisite_objective_ids')
        objectives[objective_id] = actor.get_path_name()
assert set(objectives) == set(first['RequiredObjectiveIds'])
assert set(objectives) == {'First_RescueCitizen', 'First_Threat01', 'First_Threat02', 'First_Threat03'}
audit['checks']['objective_ids'] = objectives
threat = by_label['FM_DesignatedThreat02_Temporary']
assert isinstance(threat, unreal.WFlameMonster)
profile = threat.get_editor_property('profile')
assert profile.get_path_name() == '/Game/AI/Prototype/DA_FirstMissionRanged.DA_FirstMissionRanged'
fire_class = unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_FireBolt.AS_FireBolt_C')
assert threat.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class') == fire_class
for index in (1, 3):
    melee = by_label['FM_DesignatedThreat%02d_Temporary' % index]
    assert melee.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_PrototypeMelee_C'
audit['checks']['roles'] = {'melee': ['First_Threat01', 'First_Threat03'], 'ranged': 'First_Threat02'}

layout = by_label['FM_SeedLayout']
assert str(layout.get_editor_property('layout_id')) == first['SeedLayoutId'] == 'FirstCourtyard'
variants = layout.get_editor_property('variants')
assert {str(v.get_editor_property('variant_id')) for v in variants} == {'Courtyard', 'NorthLane', 'SouthLane'}
# commandlet에는 에디터 프레임이 없으므로 기존 보조 API로 로딩 잠금·등록 대기를 처리한다.
# 이 월드는 저장하지 않는다. 경로 검사는 에디터 기하 검토이며 런타임 시드 등록 성공의 증거는 아니다.
bounds = next(a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
    unreal.Vector(500, -250, 92), unreal.Vector(1200, 550, 92))
placements = {}
paths = {}
entry = layout.get_editor_property('entry')
for variant in variants:
    moves = variant.get_editor_property('moves')
    assert len(moves) == 7
    assert sum(m.get_editor_property('subject') == threat for m in moves) == 1
    placements[str(variant.get_editor_property('variant_id'))] = [
        {'subject': m.get_editor_property('subject').get_path_name(),
         'anchor': m.get_editor_property('anchor').get_path_name(),
         'position': [m.get_editor_property('anchor').get_actor_location().x,
                      m.get_editor_property('anchor').get_actor_location().y,
                      m.get_editor_property('anchor').get_actor_location().z]} for m in moves]
    checked = {}
    for move in moves:
        location = move.get_editor_property('anchor').get_actor_location()
        path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, entry.get_actor_location(), location)
        assert path and path.is_valid() and not path.is_partial(), (variant.get_editor_property('variant_id'), move.get_editor_property('subject').get_actor_label())
        checked[move.get_editor_property('subject').get_actor_label()] = round(path.get_path_length(), 1)
    paths[str(variant.get_editor_property('variant_id'))] = checked
audit['checks']['preserved_seed_references'] = placements
audit['checks']['editor_navigation_paths_cm'] = paths
exits = [a for a in actors if isinstance(a, unreal.WMissionExtractionPoint)]
assert len(exits) == 1
assert str(exits[0].get_editor_property('extraction_id')) == first['ExtractionPointId']
audit['checks']['extraction_id'] = str(exits[0].get_editor_property('extraction_id'))

fire = unreal.get_default_object(fire_class)
assert fire.get_editor_property('max_range') == 1200.0
assert abs(fire.get_editor_property('windup_seconds') - 0.65) < 0.001
assert 'Skill.Element.Fire' in fire.get_editor_property('ability_tags').export_text()
water = unreal.get_default_object(unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C'))
assert water.get_editor_property('max_range') == 0.0
assert water.get_editor_property('windup_seconds') == 0.0
assert 'Skill.Element.Water' in water.get_editor_property('ability_tags').export_text()
projectile = unreal.get_default_object(fire.get_editor_property('projectile_class'))
move = projectile.get_editor_property('movement')
assert move.get_editor_property('initial_speed') == 650.0
assert not move.get_editor_property('is_homing_projectile')
assert move.get_editor_property('projectile_gravity_scale') == 0.0
assert move.get_editor_property('sweep_collision')
audit['checks']['fire_bolt'] = {'range_cm': 1200, 'windup_seconds': 0.65, 'speed_cm_s': 650, 'homing': False,
                              'damage': fire.get_editor_property('damage'), 'ignition_bonus': fire.get_editor_property('additional_ignition_probability')}

# 첫 미션의 액터 인스턴스만 바꿨으므로 기존 테스트 맵과 BP의 근접 장착은 그대로다.
snapshot = json.loads((ROOT / 'Docs/FirstMissionBlockout/LayoutSnapshot.json').read_text(encoding='utf-8'))
assert hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest() == snapshot['test_mission_sha256']
flame_default = unreal.get_default_object(threat.get_class())
assert flame_default.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_PrototypeMelee_C'
audit['checks']['prototype_flame_defaults_preserved'] = True
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
assert any(isinstance(a, unreal.WMissionPanel) for a in editor.get_all_level_actors())
audit['checks']['station_and_mission_rows_preserved'] = sorted(rows)
audit['pass'] = True
(ROOT / 'Docs/FirstMissionBlockout/RangedEnemyReview.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_MISSION_RANGED_REVIEW_PASS ' + json.dumps(audit, ensure_ascii=False))
