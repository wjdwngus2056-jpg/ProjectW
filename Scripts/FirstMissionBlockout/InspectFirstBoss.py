"""새 프로세스에서 저장된 보스 구성·필수 목표·기존 첫 미션 보존을 읽기 전용으로 확인한다."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
report = json.loads((ROOT / 'Docs/FirstMissionBlockout/FirstBossContentValidation.json').read_text(encoding='utf-8'))
for path, digest in report['preserved_sha256'].items():
    assert hashlib.sha256((ROOT / path).read_bytes()).hexdigest() == digest, path
table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = {r['Name']: r for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
assert set(rows['Mission_FirstCourtyard']['RequiredObjectiveIds']) == {'First_RescueCitizen', 'First_Threat01', 'First_Threat02', 'First_Threat03'}
assert rows['Mission_FirstCourtyard']['SeedLayoutId'] == 'FirstCourtyard'
row = rows['Mission_FirstBossValidation']
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstBoss_Validation')
actors = editor.get_all_level_actors()
objectives = {}
for actor in actors:
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        key = str(objective.get_editor_property('objective_id'))
        assert key not in objectives
        objectives[key] = actor
assert set(objectives) == set(row['RequiredObjectiveIds']) == {'Boss_RescueCitizen', 'Boss_FirstBoss'}
boss = objectives['Boss_FirstBoss']
assert isinstance(boss, unreal.WCombatTarget)
assert [str(i) for i in boss.get_component_by_class(unreal.WMissionObjectiveComponent).get_editor_property('prerequisite_objective_ids')] == ['Boss_RescueCitizen']
skills = boss.get_component_by_class(unreal.WSkillComponent)
classes = skills.get_editor_property('additional_ability_classes')
definitions = [unreal.get_default_object(c) for c in classes]
ids = [str(d.get_editor_property('ability_id')) for d in definitions]
assert ids == report['boss_abilities']
assert [str(i) for i in boss.get_editor_property('profile').get_editor_property('attack_ability_ids')] == ids
assert not skills.get_editor_property('basic_ability_class') and not skills.get_editor_property('special_ability_class')
assert definitions[0].get_editor_property('radius') == 600
burst = definitions[1]
assert burst.get_editor_property('min_burst_count') == 3 and burst.get_editor_property('max_burst_count') == 5
assert abs(burst.get_editor_property('burst_interval') - 0.35) < 0.001
assert burst.get_editor_property('projectile_class') == unreal.get_default_object(unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_FireBolt.AS_FireBolt_C')).get_editor_property('projectile_class')
stomp = definitions[2]
assert stomp.get_editor_property('cell_size') == 200 and stomp.get_editor_property('lifetime_seconds') == 2.5
exit_points = [a for a in actors if isinstance(a, unreal.WMissionExtractionPoint)]
assert len(exit_points) == 1 and str(exit_points[0].get_editor_property('extraction_id')) == row['ExtractionPointId']
bounds = next(a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(3900, 2900, 650), unreal.Vector(-1100, 0, 92), unreal.Vector(650, 0, 92), 2)
for name, start, end in [('entry_rescue', (-1100, 0, 92), (-900, 350, 92)),
                         ('entry_boss', (-1100, 0, 92), (650, 0, 92)),
                         ('boss_exit', (650, 0, 92), (-1100, 0, 92))]:
    # 액터 원점의 발밑/표식 높이가 아니라 보행 높이의 이동 지점을 검사한다. 탈출은 진입점과 같은 위치다.
    path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, unreal.Vector(*start), unreal.Vector(*end))
    assert path and path.is_valid() and not path.is_partial(), name
report['fresh_process_review'] = {'pass': True, 'gameplay_executed': False, 'required_objectives': sorted(objectives),
    'boss_actor': boss.get_path_name(), 'shared_controller': str(boss.get_editor_property('ai_controller_class').get_name()),
    'editor_navigation': 'entry to rescue / boss / extraction complete', 'manual_play': 'pending'}
(ROOT / 'Docs/FirstMissionBlockout/FirstBossContentValidation.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_BOSS_REVIEW_PASS ' + json.dumps(report, ensure_ascii=False))
