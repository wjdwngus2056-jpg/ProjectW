"""첫 미션의 기존 건물 BP에 부위별 화재와 원래 색을 보존하는 그을림 재질을 작성한다."""
import hashlib
import json
import runpy
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
LIB = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = '/Game/Mission/FirstMission/Materials'
MAP = '/Game/Level/L_FirstMission_Blockout'
SCORCH = unreal.load_asset('/Game/Actors/Fire/Materials/MF_FireScorch')
FLAMES = unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop')
PURPOSE = '테스트용 임시 블록아웃: 메시 부위별 발화·진압·누적 그을림. 부분 파손/붕괴 없음.'


def save(asset):
    LIB.set_metadata_tag(asset, 'PrototypePurpose', PURPOSE)
    assert LIB.save_loaded_asset(asset, only_if_is_dirty=False)


def material(kind):
    path = FOLDER + '/M_FirstMissionFire_' + kind
    if LIB.does_asset_exist(path):
        return unreal.load_asset(path)
    source = unreal.load_asset('/Game/Level/Blockout/Materials/M_BO_' + ('Timber' if kind == 'Timber' else 'Tile'))
    assert isinstance(source, unreal.Material)
    wrapped = ASSETS.duplicate_asset(path.rsplit('/', 1)[1], FOLDER, source)
    assert wrapped
    call = MEL.create_material_expression(wrapped, unreal.MaterialExpressionMaterialFunctionCall, 400, 0)
    assert call.set_material_function(SCORCH)
    for prop, name in [(unreal.MaterialProperty.MP_BASE_COLOR, 'BaseColor'), (unreal.MaterialProperty.MP_ROUGHNESS, 'Roughness')]:
        node = MEL.get_material_property_input_node(wrapped, prop)
        output = MEL.get_material_property_input_node_output_name(wrapped, prop)
        if not node:
            assert name == 'Roughness', '원본 색 연결을 찾을 수 없음'
            node = MEL.create_material_expression(wrapped, unreal.MaterialExpressionConstant, 0, 200)
            node.set_editor_property('r', 0.8)
            output = ''
        assert MEL.connect_material_expressions(node, output, call, name)
    for name, slot in [('BurnAmount', 0), ('Heat', 1), ('Seed', 2)]:
        param = MEL.create_material_expression(wrapped, unreal.MaterialExpressionScalarParameter, 0, 450 + slot * 150)
        param.set_editor_property('parameter_name', 'Fire' + name)
        param.set_editor_property('default_value', 0)
        param.set_editor_property('use_custom_primitive_data', True)
        param.set_editor_property('primitive_data_index', slot)
        assert MEL.connect_material_expressions(param, '', call, name)
    local = MEL.create_material_expression(wrapped, unreal.MaterialExpressionPreSkinnedPosition, 0, 1000)
    interpolator = MEL.create_material_expression(wrapped, unreal.MaterialExpressionVertexInterpolator, 200, 1000)
    assert MEL.connect_material_expressions(local, '', interpolator, '')
    assert MEL.connect_material_expressions(interpolator, '', call, 'LocalPosition')
    for output, prop in [('ScorchedBaseColor', unreal.MaterialProperty.MP_BASE_COLOR),
                         ('ScorchedRoughness', unreal.MaterialProperty.MP_ROUGHNESS),
                         ('EmberEmission', unreal.MaterialProperty.MP_EMISSIVE_COLOR)]:
        assert MEL.connect_material_property(call, output, prop)
    assert not MEL.recompile_material(wrapped)
    save(wrapped)
    return wrapped


def configure_section_fire(world):
    if LIB.does_asset_exist('/Game/Mission/FirstMission/Buildings/BP_FM_CourtyardHouse'):
        configure = runpy.run_path(str(Path(__file__).with_name('ConfigureModularBuildings.py')))['configure_modular_buildings']
        return configure(world)
    assert SCORCH and FLAMES
    timber, roof = material('Timber'), material('Roof')
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = editor.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in actors}
    fixed_path = '/Game/Mission/FirstMission/Zones/BP_FirstMissionFarHouse'
    if 'FM_FixedFarHouse' not in by_label:
        pieces = [a for a in actors if a.get_actor_label().startswith('FM_FarHouse_')]
        assert len(pieces) == 9
        boxes = [a.get_actor_bounds(False) for a in pieces]
        low = [min(getattr(c, axis) - getattr(e, axis) for c, e in boxes) for axis in ('x', 'y', 'z')]
        high = [max(getattr(c, axis) + getattr(e, axis) for c, e in boxes) for axis in ('x', 'y', 'z')]
        center = unreal.Vector(*((a + b) / 2 for a, b in zip(low, high)))
        bp = unreal.load_asset(fixed_path) if LIB.does_asset_exist(fixed_path) else unreal.WMissionZoneBuilder.harvest_zone(fixed_path, pieces)
        assert bp
        save(bp)
        fixed = editor.spawn_actor_from_class(bp.generated_class(), unreal.Vector())
        current, _ = fixed.get_actor_bounds(False)
        fixed.set_actor_location(center - current, False, False)
        fixed.set_actor_label('FM_FixedFarHouse')
        fixed.set_folder_path('FirstMission/25_ReusableZones')
        fixed.tags = [unreal.Name('FirstMissionBlockout')]
        for piece in pieces:
            assert editor.destroy_actor(piece)
    counts = {}
    for path, initial in [('/Game/Mission/FirstMission/Zones/BP_Zone_Alley', True),
                          ('/Game/Mission/FirstMission/Zones/BP_Zone_Detour', False),
                          (fixed_path, False)]:
        bp = unreal.load_asset(path)
        count = unreal.WFireSurfaceBuilder.configure_building(bp, timber, roof, FLAMES, initial)
        assert count == 13, (path, count)
        counts[path] = count
        save(bp)
    # 기존 배치 인스턴스에 저장된 원본 재질 오버라이드도 새 부위 재질로 갱신한다.
    # BP 기본값은 새 배치에 사용되고 현재 맵의 인스턴스도 같은 값을 저장해야 한다.
    for actor in editor.get_all_level_actors():
        for state in actor.get_components_by_class(unreal.WFireStateComponent):
            prop = str(state.get_editor_property('surface_component').get_editor_property('component_property'))
            if prop == 'None':
                continue
            mesh = actor.get_editor_property(prop)
            mesh.set_material(0, timber if '_Post_' in prop else roof)
        meshes = actor.get_components_by_class(unreal.StaticMeshComponent)
        posts = [m for m in meshes if '_Post_' in m.get_name()]
        masses = [m for m in meshes if '_Mass' in m.get_name()]
        if posts and masses:
            # 원본 인스턴스의 Transform 오버라이드도 기둥 안쪽 면에 맞춘다. 반복해도 더 줄어들지 않는다.
            mass = masses[0]
            center = mass.get_editor_property('relative_location')
            old_scale = mass.get_editor_property('relative_scale3d')
            half_x = min(abs(m.get_editor_property('relative_location').x - center.x) - m.get_editor_property('relative_scale3d').x * 50 + 2 for m in posts)
            half_y = min(abs(m.get_editor_property('relative_location').y - center.y) - m.get_editor_property('relative_scale3d').y * 50 + 2 for m in posts)
            mass.set_relative_scale3d(unreal.Vector(half_x / 50, half_y / 50, old_scale.z))
    unreal.log('FIRST_MISSION_SECTION_FIRE_CONFIGURED ' + json.dumps(counts))


if __name__ == '__main__':
    before = hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest()
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    assert world
    configure_section_fire(world)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    bounds = next(a for a in editor.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume))
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()
    assert before == hashlib.sha256((ROOT / 'Content/Level/L_Prototype_Mission.umap').read_bytes()).hexdigest()

