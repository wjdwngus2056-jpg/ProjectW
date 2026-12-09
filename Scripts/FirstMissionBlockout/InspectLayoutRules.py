"""규칙·재현성과 최신 NavMesh를 검토한다. 플레이·목표 완료·맵 저장은 하지 않는다."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
actors = {a.get_actor_label(): a for a in E.get_all_level_actors()}
rules = actors['FM_LayoutRules']
layout = actors['FM_SeedLayout']
entry = actors['FM_Entry'].get_actor_location()
extraction = actors['FM_EntryExtraction_Temporary'].get_actor_location()
assert entry == unreal.Vector(-1770, -700, 96)
assert extraction == unreal.Vector(-1770, -700, 8)
assert str(actors['FM_EntryExtraction_Temporary'].get_editor_property('extraction_id')) == 'First_EntryExit'
assert not layout.get_editor_property('variants') and layout.get_editor_property('rules') == rules
subjects = list(rules.get_editor_property('subjects'))
buildings = list(rules.get_editor_property('buildings'))
assert len(subjects) == 7 and len(buildings) == 3
assert not any(isinstance(a, unreal.WFirePassage) for a in E.get_all_level_actors()), 'retired suppression gate remains'
assert rules.validate_generated_fire_bindings(), 'saved gate references'
assert [len(b.get_editor_property('building').get_components_by_class(unreal.WFireStateComponent)) for b in buildings] == [70, 35, 24]
objectives = {}
for a in E.get_all_level_actors():
    objective = a.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        key = str(objective.get_editor_property('objective_id'))
        assert key not in objectives and not objective.get_editor_property('prerequisite_objective_ids')
        objectives[key] = a
assert set(objectives) == {'First_RescueCitizen', 'First_Threat01', 'First_Threat02', 'First_Threat03'}
assert objectives['First_Threat02'].get_editor_property('profile').get_name() == 'DA_FirstMissionRanged'
assert objectives['First_Threat02'].get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_FireBolt_C'
for key in ('First_Threat01', 'First_Threat03'):
    assert objectives[key].get_component_by_class(unreal.WSkillComponent).get_editor_property('basic_ability_class').get_name() == 'AS_PrototypeMelee_C'
report = {'engine':'5.8.3', 'gameplay_executed':False, 'manual_play':'pending', 'seeds':{}, 'navigation':{}}
mode = unreal.get_default_object(world.get_world_settings().get_editor_property('default_game_mode'))
pawn = unreal.get_default_object(mode.get_editor_property('default_pawn_class'))
capsule = pawn.get_component_by_class(unreal.CapsuleComponent)
report['player_capsule_cm'] = {'radius':capsule.get_unscaled_capsule_radius(), 'half_height':capsule.get_unscaled_capsule_half_height()}

def vec(v):
    return [round(v.x, 3), round(v.y, 3), round(v.z, 3)]

def transform(t):
    return [vec(t.translation), vec(t.rotation.euler()), vec(t.scale3d)]

def geometry():
    meshes = []
    for c in rules.get_components_by_class(unreal.StaticMeshComponent):
        m = c.get_editor_property('static_mesh')
        if not m:
            continue
        if isinstance(c, unreal.InstancedStaticMeshComponent):
            transforms = [transform(c.get_instance_transform(i, world_space=True)) for i in range(c.get_instance_count())]
        else:
            transforms = [transform(c.get_world_transform())]
        meshes.append([m.get_path_name(), transforms])
    return {'buildings':[transform(b.get_editor_property('building').get_actor_transform()) for b in buildings],
            'meshes':sorted(meshes, key=lambda m:json.dumps(m,sort_keys=True)),
            'subjects':[vec(s.get_editor_property('subject').get_actor_location()) for s in subjects]}

def build():
    unreal.WAIAssetBuilder.build_prototype_navigation(actors['FM_NavigationBounds'], unreal.Vector(8400,6000,1000),
        entry, rules.get_editor_property('yard_center'))

def path(start, end, context=''):
    p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, start, end)
    assert p and p.is_valid() and not p.is_partial(), (vec(start),vec(end))
    points = list(p.get_editor_property('path_points'))
    assert points and (points[-1].x-end.x)**2+(points[-1].y-end.y)**2 <= 45**2, (context,vec(end),[vec(p) for p in points])
    return {'length_cm':round(p.get_path_length(),2),'points':[vec(v) for v in points]}

seeds = [0,1,2,3,4,17,-1,-2147483648,2147483647]
signatures = {}

def inspect_gate_fire():
    assert rules.validate_generated_fire_bindings()
    states = list(rules.get_editor_property('generated_fire_states'))
    presentations = list(rules.get_editor_property('generated_fire_presentations'))
    assert len(states) == len(presentations) == len(rules.get_components_by_class(unreal.WFireStateComponent)) == 8
    meshes = {m.get_name():m for m in rules.get_editor_property('generated_meshes')}
    for state in states:
        reference = str(state.get_editor_property('surface_component').get_editor_property('path_to_component'))
        surface = meshes[reference]
        assert state.get_editor_property('maximum_burn_resistance') == 180
        assert not state.get_editor_property('starts_burning')
        assert surface.get_editor_property('static_mesh') in [rules.get_editor_property(p) for p in ('gate_column','gate_beam','gate_roof')]
        assert surface.get_collision_response_to_channel(unreal.CollisionChannel.cast(15)) == unreal.CollisionResponseType.ECR_BLOCK
        original = surface.get_editor_property('static_mesh').get_material(0)
        scorch = surface.get_material(0)
        for role in ('BaseColorTexture','RoughnessTexture','NormalTexture','MetallicTexture'):
            assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(original,role) == unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(scorch,role)
    return len(states)

for seed in seeds:
    assert rules.generate_layout(seed), seed
    assert rules.finish_editor_decoration(), seed
    assert rules.validate_gate_apron(), seed
    gate_parts = inspect_gate_fire()
    g = geometry()
    # 실제 PCG 인스턴스까지 비교한다. 생성 시 이름이 달라지는 컴포넌트 이름은 형상에 포함하지 않는다.
    signatures[seed] = hashlib.sha256(json.dumps(g,sort_keys=True).encode()).hexdigest()
    report['seeds'][str(seed)] = {'signature':signatures[seed], 'gate':vec(rules.get_editor_property('gate_center')),
        'inward':vec(rules.get_editor_property('gate_inward')), 'buildings':g['buildings'],
        'perimeter':[vec(p) for p in rules.get_editor_property('perimeter')],
        'gate_fire_parts':gate_parts,
        'decoration_points':len(rules.get_editor_property('decoration_points')),
        'instances':sum(c.get_instance_count() for c in rules.get_components_by_class(unreal.InstancedStaticMeshComponent))}
    assert report['seeds'][str(seed)]['instances'] == report['seeds'][str(seed)]['decoration_points'] > 0
    assert rules.generate_layout(seed) and rules.finish_editor_decoration()
    assert signatures[seed] == hashlib.sha256(json.dumps(geometry(),sort_keys=True).encode()).hexdigest(), seed

# 제작자가 주동의 위치·회전을 고정해도 다른 시드에서 그 입력을 유지하는지 확인한다.
assert rules.generate_layout(0) and rules.finish_editor_decoration()
original = [b.copy() for b in rules.get_editor_property('buildings')]
fixed = [b.copy() for b in original]
fixed_transform = fixed[0].get_editor_property('building').get_actor_transform()
fixed[0].set_editor_property('use_fixed_placement', True)
fixed[0].set_editor_property('fixed_placement', fixed_transform)
rules.set_editor_property('buildings', fixed)
for seed in (0, 1):
    assert rules.generate_layout(seed) and rules.finish_editor_decoration()
    assert transform(fixed[0].get_editor_property('building').get_actor_transform()) == transform(fixed_transform)
    assert rules.validate_gate_apron()
rules.set_editor_property('buildings', original)
report['fixed_building_input_preserved'] = True

directions = {}
for seed in seeds:
    direction = tuple(report['seeds'][str(seed)]['inward'])
    directions.setdefault(direction,seed)
assert len(directions) >= 2
for seed in directions.values():
    assert rules.generate_layout(seed) and rules.finish_editor_decoration()
    build()
    assert rules.validate_navigation(), seed
    navigation = {'targets':{s.get_editor_property('subject').get_actor_label():path(entry,s.get_editor_property('subject').get_actor_location(),s.get_editor_property('subject').get_actor_label()) for s in subjects},
              'yard':path(entry,rules.get_editor_property('yard_center')),
              'return':path(objectives['First_RescueCitizen'].get_actor_location(),unreal.Vector(-1770,-700,92)),
              'outer_gate':path(entry,rules.get_editor_property('outer_gate_center')),
              'inner_gate':path(entry,rules.get_editor_property('gate_center'))}
    # 우회 도달만으로 통과시키지 않는다. 양쪽 2m의 점이 관문 개구를 직접 통과하는지 검사한다.
    outer_apron = rules.get_editor_property('outer_gate_apron')
    outer_offset = rules.get_editor_property('outer_gate_center') - (outer_apron.min + outer_apron.max) * 0.5
    outer_direction = unreal.Vector(1,0,0) if abs(outer_offset.x) > abs(outer_offset.y) else unreal.Vector(0,1,0)
    for key, center, inward in (
            ('inner', rules.get_editor_property('gate_center'), rules.get_editor_property('gate_inward')),
            ('outer', rules.get_editor_property('outer_gate_center'), outer_direction)):
        crossing = path(center - inward * 200, center + inward * 200, key + ' gate crossing')
        assert crossing['length_cm'] <= 405, (seed, key, crossing)
        navigation[key + '_crossing'] = crossing
    report['navigation'][str(seed)] = navigation
report['suppression_gate_removed'] = True
report['same_seed_actual_geometry'] = True
report['different_gate_directions'] = True
report['all_seed_gate_aprons_clear'] = True
report['preserved_objectives'] = sorted(objectives)
snapshot = json.loads((ROOT/'Docs/FirstMissionBlockout/LayoutSnapshot.json').read_text(encoding='utf-8'))
assert hashlib.sha256((ROOT/'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest() == snapshot['test_mission_sha256']
table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = {r['Name']:r for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
assert set(rows['Mission_FirstCourtyard']['RequiredObjectiveIds']) == set(objectives)
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_FireStation')
assert any(isinstance(a,unreal.WMissionPanel) for a in E.get_all_level_actors())
assert any(isinstance(a,unreal.WPortal) and a.get_editor_property('use_selected_mission') for a in E.get_all_level_actors())
report['station_and_prototype_preserved'] = True
report['pass'] = True
(ROOT/'Docs/FirstMissionBlockout/LayoutRulesReview.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
unreal.log('FIRST_MISSION_LAYOUT_RULES_REVIEW_PASS')
