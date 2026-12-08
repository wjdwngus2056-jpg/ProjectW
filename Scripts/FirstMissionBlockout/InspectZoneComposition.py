"""저장본을 읽고 세 조합마다 현재 기하를 다시 빌드해 검사한다. 플레이/목표 보고/맵 저장 없음."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
actors = editor.get_all_level_actors()
by_label = {a.get_actor_label(): a for a in actors}
layout = by_label['FM_SeedLayout']
entry = by_label['FM_Entry']
extraction = by_label['FM_EntryExtraction_Temporary']
bounds = next(a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume))
nav = next(a for a in actors if isinstance(a, unreal.RecastNavMesh))
assert nav.get_editor_property('runtime_generation') == unreal.RuntimeGenerationType.DYNAMIC
assert entry.get_actor_location() == unreal.Vector(-1770, -700, 96)
assert extraction.get_actor_location() == unreal.Vector(-1770, -700, 8)
assert str(extraction.get_editor_property('extraction_id')) == 'First_EntryExit'
report = {'gameplay_executed': False, 'manual_play': 'pending', 'engine': '5.8.3', 'variants': {}}

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = {r['Name']: r for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
objectives = {}
for actor in actors:
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        key = str(objective.get_editor_property('objective_id'))
        assert key not in objectives
        assert not objective.get_editor_property('prerequisite_objective_ids')
        objectives[key] = actor
assert set(objectives) == set(rows['Mission_FirstCourtyard']['RequiredObjectiveIds']) == {
    'First_RescueCitizen', 'First_Threat01', 'First_Threat02', 'First_Threat03'}
ranged = objectives['First_Threat02']
assert ranged.get_editor_property('profile').get_name() == 'DA_FirstMissionRanged'
assert ranged.get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_FireBolt_C'
for key in ('First_Threat01', 'First_Threat03'):
    assert objectives[key].get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_PrototypeMelee_C'
variants = [v.copy() for v in layout.get_editor_property('variants')]
assert {str(v.get_editor_property('variant_id')) for v in variants} == {'Courtyard', 'NorthLane', 'SouthLane'}
# 런타임과 같은 선택 API를 읽기만 한다. 배열 순서 변경, 음수/경계 시드도 재현한다.
seeds = [0, 1, 2, 3, 4, 5, 17, 12291, -1, -2147483648, 2147483647]
selected = {str(seed): str(layout.select_variant_id(seed)) for seed in seeds}
layout.set_editor_property('variants', list(reversed(variants)))
assert selected == {str(seed): str(layout.select_variant_id(seed)) for seed in seeds}
layout.set_editor_property('variants', variants)
assert set(selected.values()) == {'Courtyard', 'NorthLane', 'SouthLane'}
report['seed_selection'] = selected
gate = by_label['FM_FireShortcut_Temporary']
blocker = gate.get_editor_property('passage_blocker')
assert blocker.get_editor_property('dynamic_obstacle')
assert by_label['FM_FireShortcut_Temporary'].get_component_by_class(unreal.WFireStateComponent).get_editor_property('starts_burning')


def build():
    # commandlet의 로딩 잠금/등록 처리는 기존 에디터 전용 보조를 사용한다.
    # helper의 >=3점 조건은 직선 경로에는 맞지 않으므로 아래에서 각 실제 경로를 직접 검사한다.
    unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        entry.get_actor_location(), unreal.Vector(250, -650, 92))


def path(start, end, name):
    found = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, start, end)
    assert found and found.is_valid() and not found.is_partial(), name
    points = found.get_editor_property('path_points')
    assert points and (points[-1].x - end.x) ** 2 + (points[-1].y - end.y) ** 2 <= 45 ** 2, (name, points[-1], end)
    return {'length_cm': round(found.get_path_length(), 1),
            'points': [[round(p.x, 1), round(p.y, 1), round(p.z, 1)] for p in points]}


for variant in variants:
    key = str(variant.get_editor_property('variant_id'))
    moves = list(variant.get_editor_property('moves'))
    zones = list(variant.get_editor_property('zone_moves'))
    assert len(moves) == 7 and len(zones) == 3, (key, len(moves), len(zones))
    assert sum(m.get_editor_property('subject') == ranged for m in moves) == 1
    zone_definitions = []
    for move in zones:
        zone = move.get_editor_property('subject')
        assert zone.get_class().get_path_name().startswith('/Game/Mission/FirstMission/Zones/BP_Zone_')
        # 구역이 재사용 건물 ChildActor를 포함해도 실제 하위 기하까지 검토한다.
        meshes = list(zone.get_components_by_class(unreal.StaticMeshComponent))
        for child in zone.get_all_child_actors(include_descendants=True):
            meshes += list(child.get_components_by_class(unreal.StaticMeshComponent))
        assert len(meshes) >= 2
        assert all(c.get_editor_property('mobility') == unreal.ComponentMobility.MOVABLE for c in meshes)
        assert any(c.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION for c in meshes)
        zone_definitions.append({'asset': zone.get_class().get_path_name(), 'meshes': len(meshes)})
    for move in zones + moves:
        subject, anchor = move.get_editor_property('subject'), move.get_editor_property('anchor')
        assert subject.set_actor_location_and_rotation(anchor.get_actor_location(), anchor.get_actor_rotation(), False, False)
    gate.get_component_by_class(unreal.WFireStateComponent).set_editor_property('starts_burning', True)
    # AActor::PostEditChangeProperty의 정식 재구성/재등록 경로로 OnConstruction 미리보기를 갱신한다.
    gate.set_editor_property('initial_life_span', gate.get_editor_property('initial_life_span'))
    assert gate.get_editor_property('passage_blocker').get_collision_enabled() == unreal.CollisionEnabled.QUERY_AND_PHYSICS
    build()
    current = {'zone_assets': zone_definitions, 'targets': {}, 'closed_routes': {}, 'open_routes': {}}
    for move in moves:
        subject = move.get_editor_property('subject')
        current['targets'][subject.get_actor_label()] = path(entry.get_actor_location(), subject.get_actor_location(), (key, subject.get_actor_label()))
    current['targets']['extraction'] = path(objectives['First_RescueCitizen'].get_actor_location(), unreal.Vector(-1770, -700, 92), (key, 'extraction'))
    # 모든 조합에 같은 출발/도착점을 사용해 목표 위치 변경과 독립적인 지형 경로 차이를 확인한다.
    probes = [('alley', entry.get_actor_location(), unreal.Vector(250, -650, 92)),
              ('courtyard', unreal.Vector(350, -300, 92), unreal.Vector(1200, 550, 92))]
    for name, start, end in probes:
        current['closed_routes'][name] = path(start, end, (key, name, 'closed'))
    assert max(p[1] for p in current['closed_routes']['alley']['points']) > 450, (key, 'burning gate bypassed')
    # 검토 월드에서 통로의 실제 modifier/보행 충돌만 연다. 진압 스킬/런타임 상태 전이 증거는 아니다.
    gate.get_component_by_class(unreal.WFireStateComponent).set_editor_property('starts_burning', False)
    gate.set_editor_property('initial_life_span', gate.get_editor_property('initial_life_span'))
    assert gate.get_editor_property('passage_blocker').get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
    build()
    for name, start, end in probes:
        current['open_routes'][name] = path(start, end, (key, name, 'open'))
    assert current['open_routes']['alley']['length_cm'] + 500 < current['closed_routes']['alley']['length_cm'], (key, current['closed_routes'], current['open_routes'])
    report['variants'][key] = current
# 동일 좌표 경로가 모든 쌍에서 실제로 다르다. 목표 좌표만 다르게 하여 통과시키지 않는다.
signatures = [json.dumps(v['closed_routes'], sort_keys=True) for v in report['variants'].values()]
assert len(set(signatures)) == len(variants)
report['preserved_objectives'] = sorted(objectives)
report['roles'] = {'melee': 2, 'fire_bolt_ranged': 1}
report['entry'] = [-1770, -700, 96]
report['extraction'] = [-1770, -700, 8]
snapshot = json.loads((ROOT / 'Docs/FirstMissionBlockout/LayoutSnapshot.json').read_text(encoding='utf-8'))
assert hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest() == snapshot['test_mission_sha256']
report['prototype_mission_sha256_preserved'] = True
# 기존 거점 게시판/포탈과 미션 정의를 읽기만 한다.
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
assert any(isinstance(a, unreal.WMissionPanel) for a in editor.get_all_level_actors())
assert any(isinstance(a, unreal.WPortal) and a.get_editor_property('use_selected_mission') for a in editor.get_all_level_actors())
report['station_board_portal_preserved'] = True
report['mission_rows'] = sorted(rows)
report['pass'] = True
(ROOT / 'Docs/FirstMissionBlockout/ZoneCompositionReview.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_MISSION_ZONE_REVIEW_PASS ' + json.dumps(report, ensure_ascii=False))



