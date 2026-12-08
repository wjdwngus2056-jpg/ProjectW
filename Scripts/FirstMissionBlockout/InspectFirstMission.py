"""저장본의 콘텐츠·경로 확인. 플레이·자동 전투·미션 완료를 실행하지 않고 에셋도 저장하지 않는다."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
HERE = ROOT / 'Docs/FirstMissionBlockout'
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WORLDS = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
snapshot = json.loads((HERE / 'LayoutSnapshot.json').read_text(encoding='utf-8'))
audit = {'gameplay_executed': False, 'manual_play': 'pending', 'checks': {}}
table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
rows = {r['Name']: r for r in rows}
assert set(rows) == {'Mission_Test', 'Mission_FirstCourtyard'}
audit['checks']['mission_rows'] = rows


def objectives():
    result = {}
    for actor in ACTORS.get_all_level_actors():
        objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
        if objective:
            name = str(objective.get_editor_property('objective_id'))
            assert name not in result, name
            result[name] = {'class': actor.get_class().get_path_name(),
                            'prerequisites': [str(v) for v in objective.get_editor_property('prerequisite_objective_ids')]}
    return result


world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
old = objectives()
assert set(old) == set(rows['Mission_Test']['RequiredObjectiveIds'])
assert all(v['prerequisites'] == ['RescueCitizen'] for k, v in old.items() if k.startswith('Defeat'))
assert hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest() == snapshot['test_mission_sha256']
audit['checks']['test_mission_preserved'] = old

world = unreal.EditorLoadingAndSavingUtils.load_map(snapshot['map'])
current = objectives()
assert set(current) == set(rows['Mission_FirstCourtyard']['RequiredObjectiveIds'])
assert all(not v['prerequisites'] for v in current.values())
assert world.get_world_settings().get_editor_property('default_game_mode').get_name() == 'BP_WMissionGameMode_C'
exits = [a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.WMissionExtractionPoint)]
assert len(exits) == 1 and str(exits[0].get_editor_property('extraction_id')) == 'First_EntryExit'
assert len([a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.WAICharacter)]) == 3
assert len([a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]) == 1
audit['checks']['first_mission_objectives'] = current
audit['checks']['registered_extraction'] = 'First_EntryExit'
gate = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.WFirePassage))
nav = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh))
assert nav.get_editor_property('runtime_generation') == unreal.RuntimeGenerationType.DYNAMIC_MODIFIERS_ONLY
assert gate.get_component_by_class(unreal.WFireStateComponent).get_editor_property('starts_burning')
bounds = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume))


def build():
    # 기존 에디터 보조 API로 빌드 완료를 기다린다. 이 두 점은 모퉁이를 우회하므로 3점 이상이다.
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(500, -250, 92), unreal.Vector(1200, 550, 92))


def query():
    path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
    assert path and path.is_valid() and not path.is_partial()
    return {'length_cm': round(path.get_path_length(), 1),
            'points': [[round(p.x, 1), round(p.y, 1), round(p.z, 1)] for p in path.get_editor_property('path_points')]}


build()
closed = query()
assert max(p[1] for p in closed['points']) > 450
# 에디터 속성 변경만으로는 Shape 수정자 캐시가 갱신되지 않는다. 저장하지 않는 복사 월드에서
# 통로 Actor를 제거해 개방 지형만 확인한다. 실제 진압 전이는 사용자 플레이 확인 대상이다.
assert ACTORS.destroy_actor(gate)
build()
opened = query()
assert opened['length_cm'] < closed['length_cm'] * 0.7
assert all(p[1] < 0 for p in opened['points'])
audit['checks']['navigation'] = {'mode': 'DynamicModifiersOnly', 'burning': closed, 'open_geometry_only': opened,
    'runtime_suppression_navigation': 'pending user play; editor geometry query is not runtime proof'}

player = unreal.get_default_object(unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C'))
arm = player.get_component_by_class(unreal.SpringArmComponent)
camera = player.get_component_by_class(unreal.CameraComponent)
camera_rotation = arm.get_editor_property('relative_rotation')
audit['checks']['camera'] = {'arm_cm': arm.get_editor_property('target_arm_length'),
    'rotation': {'pitch': camera_rotation.pitch, 'yaw': camera_rotation.yaw, 'roll': camera_rotation.roll},
    'fov': camera.get_editor_property('field_of_view')}
bolt = unreal.get_default_object(unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C'))
assert 'Skill.Element.Water' in bolt.get_editor_property('ability_tags').export_text()
audit['checks']['water_bolt_suppression'] = bolt.get_editor_property('suppression_power')

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
station_actors = ACTORS.get_all_level_actors()
panels = [a.get_actor_label() for a in station_actors if isinstance(a, unreal.WMissionPanel)]
assert panels == ['BP_MissionPanel']
assert not any(a.get_actor_label() in ('FM_FirstPanelPost', 'FM_FirstPanelBoard', 'FM_FirstMissionSelection') for a in station_actors)
audit['checks']['station_panels'] = panels
audit['pass'] = True
(HERE / 'SavedContentReview.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_MISSION_SAVED_CONTENT_REVIEW ' + json.dumps(audit, ensure_ascii=False))
