"""저장된 부위 참조/재질/불연 벽과 세 조합 경로를 읽기 전용 검토 월드에서 확인한다."""
import hashlib
import json
from pathlib import Path
import runpy
import unreal

ROOT = Path(unreal.Paths.project_dir())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
assert world
if unreal.EditorAssetLibrary.get_metadata_tag(world, 'FirstMissionBuildings') == 'FirstMission.ModularBuildings.V1':
    runpy.run_path(str(ROOT / 'Scripts/FirstMissionBlockout/InspectModularBuildings.py'))
else:
    report = {'gameplay_executed': False, 'manual_play': 'pending', 'buildings': {}, 'materials': {}}
    explicit = 0
    for actor in editor.get_all_level_actors():
        states = actor.get_components_by_class(unreal.WFireStateComponent)
        bound = [state for state in states if str(state.get_editor_property('surface_component').get_editor_property('component_property')) != 'None']
        if not bound:
            continue
        assert len(bound) == 13, (actor.get_actor_label(), len(bound))
        surfaces = {}
        for state in bound:
            ref = state.get_editor_property('surface_component')
            prop = str(ref.get_editor_property('component_property'))
            mesh = actor.get_editor_property(prop)
            assert isinstance(mesh, unreal.StaticMeshComponent), (actor.get_actor_label(), prop)
            assert mesh.get_name() not in surfaces
            assert '_Post_' in prop or '_Roof_' in prop or '_Ridge' in prop
            assert mesh.get_collision_response_to_channel(unreal.CollisionChannel.cast(15)) == unreal.CollisionResponseType.ECR_BLOCK
            assert mesh.get_material(0).get_path_name().startswith('/Game/Mission/FirstMission/Materials/M_FirstMissionFire_'), (actor.get_actor_label(), prop, mesh.get_material(0).get_path_name())
            surfaces[mesh.get_name()] = {'state': state.get_name(), 'burn_resistance': state.get_editor_property('maximum_burn_resistance'),
                                        'starts_burning': state.get_editor_property('starts_burning')}
        presentations = actor.get_components_by_class(unreal.WFirePresentationComponent)
        assert len(presentations) == len(bound)
        selected = []
        for presentation in presentations:
            prop = str(presentation.get_editor_property('state_component').get_editor_property('component_property'))
            state = actor.get_editor_property(prop)
            assert state in bound and state not in selected
            selected.append(state)
            assert presentation.get_editor_property('flame_system').get_name() == 'NS_FireLoop'
        for mesh in actor.get_components_by_class(unreal.StaticMeshComponent):
            if '_Mass' in mesh.get_name() or '_Base' in mesh.get_name() or 'Stone' in mesh.get_name():
                assert mesh.get_name() not in surfaces, mesh.get_name()
        # 기존 레벨 인스턴스에도 벽 안쪽 조정이 반영돼 실제 목재 면이 노출되는지 확인한다.
        meshes = actor.get_components_by_class(unreal.StaticMeshComponent)
        mass = next(m for m in meshes if '_Mass' in m.get_name())
        center = mass.get_editor_property('relative_location')
        scale = mass.get_editor_property('relative_scale3d')
        for mesh in meshes:
            if '_Post_' in mesh.get_name():
                position = mesh.get_editor_property('relative_location')
                post_scale = mesh.get_editor_property('relative_scale3d')
                assert abs(position.x - center.x) + post_scale.x * 50 > scale.x * 50, (actor.get_actor_label(), 'post covered in X')
                assert abs(position.y - center.y) + post_scale.y * 50 > scale.y * 50, (actor.get_actor_label(), 'post covered in Y')
        # 새로 배치한 재사용 BP에도 저장된 상태/머티리얼 기본값이 있는지 검사한다.
        fresh = editor.spawn_actor_from_class(actor.get_class(), unreal.Vector(0, 0, 5000))
        assert fresh
        fresh_states = fresh.get_components_by_class(unreal.WFireStateComponent)
        assert len(fresh_states) == 13
        for state in fresh_states:
            prop = str(state.get_editor_property('surface_component').get_editor_property('component_property'))
            assert fresh.get_editor_property(prop).get_material(0).get_path_name().startswith('/Game/Mission/FirstMission/Materials/M_FirstMissionFire_')
        assert editor.destroy_actor(fresh)
        report['buildings'][actor.get_actor_label()] = surfaces
        explicit += len(bound)
    assert explicit == 39
    assert sum(s['starts_burning'] for parts in report['buildings'].values() for s in parts.values()) == 1
    report['explicit_surfaces'] = explicit
    for kind in ('Timber', 'Roof'):
        mat = unreal.load_asset('/Game/Mission/FirstMission/Materials/M_FirstMissionFire_' + kind)
        assert mat
        expressions = unreal.MaterialEditingLibrary.get_material_expressions(mat)
        params = {str(e.get_editor_property('parameter_name')): e for e in expressions if isinstance(e, unreal.MaterialExpressionScalarParameter)}
        for name, slot in [('FireBurnAmount', 0), ('FireHeat', 1), ('FireSeed', 2)]:
            assert params[name].get_editor_property('use_custom_primitive_data')
            assert params[name].get_editor_property('primitive_data_index') == slot
        assert any(isinstance(e, unreal.MaterialExpressionMaterialFunctionCall) and e.get_editor_property('material_function').get_name() == 'MF_FireScorch' for e in expressions)
        report['materials'][kind] = mat.get_path_name()
    report['prototype_mission_sha256'] = hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest()
    # 메시 일부를 조정했으므로, 기존 세 조합 검사 전체를 최신 기하에서 다시 수행한다.
    runpy.run_path(str(ROOT / 'Scripts/FirstMissionBlockout/InspectZoneComposition.py'))
    report['zone_routes'] = json.loads((ROOT / 'Docs/FirstMissionBlockout/ZoneCompositionReview.json').read_text(encoding='utf-8'))
    report['pass'] = True
    (ROOT / 'Docs/FirstMissionBlockout/SectionFireReview.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    unreal.log('FIRST_MISSION_SECTION_FIRE_REVIEW_PASS surfaces=' + str(explicit))



