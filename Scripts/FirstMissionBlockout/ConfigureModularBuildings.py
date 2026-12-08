"""기존 SideWing 모듈로 건물 3종을 조립하고 첫 미션 구역에 재사용 인스턴스로 연결한다."""
import copy
import json
import math
import re
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
HERE = Path(__file__).parent
KIT = json.loads((HERE / 'ModularBuildingKit.json').read_text(encoding='utf-8'))
LIB = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
SUB = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
FN = unreal.SubobjectDataBlueprintFunctionLibrary
OWNER = 'FirstMission.ModularBuildings.V1'
BUILDINGS = '/Game/Mission/FirstMission/Buildings'
MATERIALS = '/Game/Mission/FirstMission/Materials/Modular'
SCORCH = unreal.load_asset('/Game/Actors/Fire/Materials/MF_FireScorch')
FLAMES = unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop')
MAP = '/Game/Level/L_FirstMission_Blockout'
cache = {}


def save(asset):
    LIB.set_metadata_tag(asset, 'FirstMissionBuildingOwner', OWNER)
    assert LIB.save_loaded_asset(asset, only_if_is_dirty=False)


def compile_bp(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert bp.get_editor_property('status') == unreal.BlueprintStatus.BS_UP_TO_DATE, bp.get_path_name()


def owned(path):
    if not LIB.does_asset_exist(path):
        return None
    obj = unreal.load_asset(path)
    assert LIB.get_metadata_tag(obj, 'FirstMissionBuildingOwner') == OWNER, path
    return obj


def add(bp, parent, cls, name):
    params = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=cls, blueprint_context=bp)
    handle, reason = SUB.add_new_subobject(params=params)
    assert FN.is_handle_valid(handle), (name, str(reason))
    assert SUB.rename_subobject(handle, unreal.Text(name)), name
    data = FN.get_data(handle)
    return handle, FN.get_associated_object(data), str(FN.get_variable_name(data))


def root_handle(bp):
    handles = SUB.k2_gather_subobject_data_for_blueprint(bp)
    return next(h for h in handles if FN.is_root_component(FN.get_data(h)))


def fire_material(original):
    key = original.get_path_name()
    if key in cache:
        return cache[key]
    assert isinstance(original, unreal.MaterialInstanceConstant), key
    master = original.get_editor_property('parent')
    assert isinstance(master, unreal.Material), master
    master_path = MATERIALS + '/M_FM_ModularFire'
    wrapped = owned(master_path)
    if not wrapped:
        wrapped = TOOLS.duplicate_asset('M_FM_ModularFire', MATERIALS, master)
        inputs = {p: (MEL.get_material_property_input_node(wrapped, p),
                      MEL.get_material_property_input_node_output_name(wrapped, p))
                  for p in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_ROUGHNESS,
                            unreal.MaterialProperty.MP_EMISSIVE_COLOR)}
        assert all(node for node, output in inputs.values())
        call = MEL.create_material_expression(wrapped, unreal.MaterialExpressionMaterialFunctionCall, 500, 0)
        assert call.set_material_function(SCORCH)
        for prop, pin in [(unreal.MaterialProperty.MP_BASE_COLOR, 'BaseColor'), (unreal.MaterialProperty.MP_ROUGHNESS, 'Roughness')]:
            node, output = inputs[prop]
            assert MEL.connect_material_expressions(node, output, call, pin)
        for pin, index in [('BurnAmount', 0), ('Heat', 1), ('Seed', 2)]:
            parameter = MEL.create_material_expression(wrapped, unreal.MaterialExpressionScalarParameter, 0, 500 + index * 140)
            parameter.set_editor_property('parameter_name', 'Fire' + pin)
            parameter.set_editor_property('default_value', 0)
            parameter.set_editor_property('use_custom_primitive_data', True)
            parameter.set_editor_property('primitive_data_index', index)
            assert MEL.connect_material_expressions(parameter, '', call, pin)
        local = MEL.create_material_expression(wrapped, unreal.MaterialExpressionPreSkinnedPosition, 0, 1050)
        interpolator = MEL.create_material_expression(wrapped, unreal.MaterialExpressionVertexInterpolator, 250, 1050)
        assert MEL.connect_material_expressions(local, '', interpolator, '')
        assert MEL.connect_material_expressions(interpolator, '', call, 'LocalPosition')
        assert MEL.connect_material_property(call, 'ScorchedBaseColor', unreal.MaterialProperty.MP_BASE_COLOR)
        assert MEL.connect_material_property(call, 'ScorchedRoughness', unreal.MaterialProperty.MP_ROUGHNESS)
        emission = MEL.create_material_expression(wrapped, unreal.MaterialExpressionAdd, 800, 400)
        node, output = inputs[unreal.MaterialProperty.MP_EMISSIVE_COLOR]
        assert MEL.connect_material_expressions(node, output, emission, 'A')
        assert MEL.connect_material_expressions(call, 'EmberEmission', emission, 'B')
        assert MEL.connect_material_property(emission, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        assert not MEL.recompile_material(wrapped)
        save(wrapped)
    name = 'MI_FM_Fire_' + original.get_name().removeprefix('MI_Sobanggun_')
    result = owned(MATERIALS + '/' + name)
    if not result:
        result = TOOLS.duplicate_asset(name, MATERIALS, original)
        MEL.set_material_instance_parent(result, wrapped)
        MEL.update_material_instance(result)
        for role in ('BaseColorTexture', 'RoughnessTexture', 'NormalTexture', 'MetallicTexture'):
            assert MEL.get_material_instance_texture_parameter_value(original, role) == MEL.get_material_instance_texture_parameter_value(result, role)
        save(result)
    cache[key] = result
    return result


def wing(bays, compact=False):
    original = KIT['parts']
    result = []
    # 원본 한 칸의 피벗/연결 규격을 복사하며 길이 방향 반복 수만 바꾼다.
    for part in original:
        match = re.match(r'^(Foundation|RoomFloor|PorchFloor|Ceiling|Roof|RearWall|FrontWall|LongBeam|PorchBracket)_(\d+)', part['name'])
        if not match or int(match.group(2)) != 0:
            continue
        for index in range(bays):
            p = copy.deepcopy(part)
            p['name'] = p['name'].replace('_0', '_' + str(index), 1)
            p['location_m'][0] += index * 3
            if p['name'].startswith('FrontWall'):
                p['id'] = 'SW_WallDoor' if index == (1 if bays == 3 else 0) else ('SW_WallSolid' if compact else 'SW_WallWindow')
            if compact and (p['name'].startswith(('PorchFloor', 'PorchBracket')) or '_N2p7' in p['name']):
                continue
            if compact and p['name'].startswith('Foundation'):
                p['scale'] = [1, 300 / 466.4, 1]
                p['location_m'][1] = 0.608 * p['scale'][1]
            if compact and p['name'].startswith('Roof'):
                p['scale'] = [1, 0.78, 1]
                p['location_m'][1] = 0
            result.append(p)
    for part in original:
        match = re.match(r'^(Column|DepthBeam)_(\d+)', part['name'])
        if not match or int(match.group(2)) != 0:
            continue
        for index in range(bays + 1):
            p = copy.deepcopy(part)
            p['name'] = p['name'].replace('_0', '_' + str(index), 1)
            p['location_m'][0] += index * 3
            if compact and '_N2p7' in p['name']:
                continue
            if compact and p['name'].startswith('DepthBeam'):
                p['location_m'][1] = -1.5
                p['scale'] = [300 / 420, 1, 1]
            result.append(p)
    for name in ('LeftWall', 'RightWall', 'LeftGable', 'RightGable', 'EntranceFrame', 'DoorLeft', 'DoorRight', 'EntranceSteps'):
        p = copy.deepcopy(next(p for p in original if p['name'] == name))
        if name.startswith('Right'):
            p['location_m'][0] = bays * 3
        if name in ('EntranceFrame', 'DoorLeft', 'DoorRight', 'EntranceSteps'):
            door = 4.5 if bays == 3 else 1.5
            p['location_m'][0] += door - 4.5
        if name == 'DoorLeft':
            p['yaw_deg'] = 0
        if name == 'DoorRight':
            p['yaw_deg'] = 180
        if compact and name == 'EntranceSteps':
            p['location_m'][1] = -1.5
        if compact and 'Gable' in name:
            p['location_m'][1] = 0
            p['scale'] = [1, 0.78, 1]
        result.append(p)
    return result


def transform_parts(parts, prefix, offset, yaw=0, height=1):
    angle = math.radians(yaw)
    result = []
    for p in parts:
        x, y, z = p['location_m']
        x, y, z = x * 100, -y * 100, z * 100 * height
        scale = p.get('scale', [1, 1, 1])
        result.append({'name': prefix + '_' + p['name'], 'module': p['id'], 'group': prefix + '_' + p['group'],
                       'location': [round(x * math.cos(angle) - y * math.sin(angle) + offset[0], 4),
                                    round(x * math.sin(angle) + y * math.cos(angle) + offset[1], 4), z],
                       'yaw': yaw - p['yaw_deg'], 'scale': [scale[0], scale[1], scale[2] * height]})
    return result


def definitions():
    return {
        'CourtyardHouse': {
            'title': '툇마루 가옥과 낮은 부속채', 'origin': [-625, 50, 0],
            'parts': transform_parts(wing(3), 'Main', [450, -106], 180) +
                     transform_parts(wing(1), 'Annex', [-156, 66], 90, 0.78),
            'initial_fire': 'Main_Column_3_N2p7'},
        'PorchStore': {
            'title': '두 칸 툇마루 점포', 'origin': [1430, 1020, 0],
            'parts': transform_parts(wing(2), 'Store', [300, 38], 180), 'initial_fire': None},
        'CompactWarehouse': {
            'title': '좁은 두 칸 창고', 'origin': [1250, -890, 0],
            'parts': transform_parts(wing(2, True), 'Warehouse', [-300, 0]), 'initial_fire': None},
    }


def make_building(key, definition):
    path = BUILDINGS + '/BP_FM_' + key
    existing = owned(path)
    if existing:
        return existing
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.Actor)
    bp = TOOLS.create_asset('BP_FM_' + key, BUILDINGS, unreal.Blueprint, factory)
    root = root_handle(bp)
    FN.get_associated_object(FN.get_data(root)).set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    groups = {}
    count = 0
    for part in definition['parts']:
        if part['group'] not in groups:
            h, obj, variable = add(bp, root, unreal.SceneComponent, part['group'])
            obj.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
            groups[part['group']] = h
        h, mesh, variable = add(bp, groups[part['group']], unreal.StaticMeshComponent, part['name'])
        source = unreal.load_asset(KIT['kit_root'] + '/Mesh/SM_Sobanggun_' + part['module'])
        assert source, part['module']
        mesh.set_static_mesh(source)
        mesh.set_editor_property('relative_location', unreal.Vector(*part['location']))
        mesh.set_editor_property('relative_rotation', unreal.Rotator(pitch=0, yaw=part['yaw'], roll=0))
        mesh.set_editor_property('relative_scale3d', unreal.Vector(*part['scale']))
        mesh.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
        mesh.set_collision_profile_name('BlockAll')
        mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)
        module = part['module']
        combustible = not (module.startswith('SW_Wall') or module in ('SW_FoundationBay', 'SW_StairFlight'))
        roof = module in ('SW_RoofBay', 'SW_GableEnd', 'SW_CeilingBay')
        decoration = module == 'SW_EaveBracket'
        if roof or decoration:
            mesh.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
            mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_IGNORE)
            mesh.set_collision_response_to_channel(unreal.CollisionChannel.cast(14), unreal.CollisionResponseType.ECR_IGNORE)
            mesh.set_editor_property('can_ever_affect_navigation', False)
        mesh.set_editor_property('component_tags', [unreal.Name(module), unreal.Name('FM_ModularBuilding')])
        if not combustible:
            continue
        mesh.set_material(0, fire_material(mesh.get_material(0)))
        mesh.set_collision_response_to_channel(unreal.CollisionChannel.cast(15), unreal.CollisionResponseType.ECR_BLOCK)
        mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionResponseType.ECR_BLOCK)
        sh, state, state_variable = add(bp, root, unreal.WFireStateComponent, 'FireState_' + part['name'])
        ref = unreal.ComponentReference()
        ref.set_editor_property('component_property', variable)
        state.set_editor_property('surface_component', ref)
        state.set_editor_property('maximum_burn_resistance', 180)
        state.set_editor_property('starts_burning', part['name'] == definition['initial_fire'])
        settings = state.get_editor_property('spread_settings')
        settings.set_editor_property('radius', 160)
        settings.set_editor_property('interval', 2)
        settings.set_editor_property('ignition_probability', 0.15)
        state.set_editor_property('spread_settings', settings)
        ph, presentation, pv = add(bp, root, unreal.WFirePresentationComponent, 'FirePresentation_' + part['name'])
        state_ref = unreal.ComponentReference()
        state_ref.set_editor_property('component_property', state_variable)
        presentation.set_editor_property('state_component', state_ref)
        presentation.set_editor_property('flame_system', FLAMES)
        presentation.set_editor_property('flame_size_multiplier', 0.5)
        count += 1
    LIB.set_metadata_tag(bp, 'BuildingTitle', definition['title'])
    LIB.set_metadata_tag(bp, 'BuildingMeshCount', str(len(definition['parts'])))
    LIB.set_metadata_tag(bp, 'BuildingFireCount', str(count))
    compile_bp(bp)
    save(bp)
    return bp


def replace_zone_building(zone, building, origin):
    bp = unreal.load_asset(zone.get_class().get_path_name().split('.')[0])
    # 상태 컴포넌트는 공간상의 부모가 없으므로 자식 승격 삭제와 분리한다.
    removed = unreal.WFireSurfaceBuilder.clear_surface_bindings(bp)
    pos = zone.get_actor_location()
    if not LIB.get_metadata_tag(bp, 'ZoneRootLocation'):
        LIB.set_metadata_tag(bp, 'ZoneRootLocation', json.dumps([pos.x, pos.y, pos.z]))
        save(bp)
    if LIB.get_metadata_tag(bp, 'FirstMissionBuildingOwner') == OWNER:
        if removed:
            save(bp)
            zone.set_editor_property('initial_life_span', zone.get_editor_property('initial_life_span'))
        return
    root = root_handle(bp)
    handles = SUB.k2_gather_subobject_data_for_blueprint(bp)
    remove = []
    for h in handles:
        data = FN.get_data(h)
        if not FN.is_component(data) or FN.is_root_component(data):
            continue
        obj = FN.get_associated_object(data)
        name = str(FN.get_variable_name(data))
        if isinstance(obj, unreal.StaticMeshComponent) and 'Stone' not in name:
            remove.append(h)
    assert SUB.delete_subobjects(context_handle=root, subobjects_to_delete=remove, bp_context=bp) == len(remove)
    compile_bp(bp)
    root = root_handle(bp)
    h, child, variable = add(bp, root, unreal.ChildActorComponent, 'Building')
    assert abs(zone.get_actor_rotation().yaw) < 0.01
    pos = zone.get_actor_location()
    child.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
    child.set_editor_property('relative_location', unreal.Vector(origin[0] - pos.x, origin[1] - pos.y, origin[2] - pos.z))
    child.set_editor_property('child_actor_class', building.generated_class())
    compile_bp(bp)
    save(bp)


def configure_modular_buildings(world):
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    by_label = {a.get_actor_label(): a for a in editor.get_all_level_actors()}
    # 전체 블록아웃을 새로 작성한 경우에도 원래 고정 가옥 자리를 같은 피벗으로 교체한다.
    if 'FM_FixedFarHouse' not in by_label:
        wrapper_bp = unreal.load_asset('/Game/Mission/FirstMission/Zones/BP_FirstMissionFarHouse')
        location = json.loads(LIB.get_metadata_tag(wrapper_bp, 'ZoneRootLocation'))
        fixed = editor.spawn_actor_from_class(wrapper_bp.generated_class(), unreal.Vector(*location))
        fixed.set_actor_label('FM_FixedFarHouse')
        fixed.set_folder_path('FirstMission/25_ReusableZones')
        fixed.tags = [unreal.Name('FirstMissionBlockout')]
        by_label['FM_FixedFarHouse'] = fixed
        for actor in editor.get_all_level_actors():
            if actor.get_actor_label().startswith('FM_FarHouse_'):
                assert editor.destroy_actor(actor)
    defs = definitions()
    built = {key: make_building(key, definition) for key, definition in defs.items()}
    for label, key in [('FM_Zone_Alley', 'CourtyardHouse'), ('FM_Zone_Detour', 'PorchStore'),
                       ('FM_FixedFarHouse', 'CompactWarehouse')]:
        replace_zone_building(by_label[label], built[key], defs[key]['origin'])
    LIB.set_metadata_tag(world, 'FirstMissionBuildings', OWNER)
    (ROOT / 'Docs/FirstMissionBlockout/ModularBuildingDefinitions.json').write_text(json.dumps(defs, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    unreal.log('FIRST_MISSION_MODULAR_BUILDINGS_CONFIGURED')


if __name__ == '__main__':
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    assert world
    configure_modular_buildings(world)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    bounds = next(a for a in editor.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume))
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()

