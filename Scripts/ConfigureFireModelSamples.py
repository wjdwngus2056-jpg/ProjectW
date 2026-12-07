"""기존 13개 화재 테스트를 제작된 소품·바닥 모델로 바꾸고 원본 PBR 표면을 보존한다."""
import json
import shutil
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
MEL = unreal.MaterialEditingLibrary
LIB = unreal.EditorAssetLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = '/Game/Actors/Fire/Materials/ModelSamples'
OWNER = 'FirePresentation.ModelSamples.V2'
SCORCH = unreal.load_asset('/Game/Actors/Fire/Materials/MF_FireScorch')
original = ROOT / 'Content/Level/L_Prototype_Mission.umap'
backup = ROOT / 'Saved/FirePresentation/BeforeModelSamples/L_Prototype_Mission.umap'
if not backup.exists():
    backup.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(original, backup)


def save(obj):
    LIB.set_metadata_tag(obj, 'FireSampleOwner', OWNER)
    assert LIB.save_loaded_asset(obj, only_if_is_dirty=False)


def duplicate(source, name):
    path = FOLDER + '/' + name
    if LIB.does_asset_exist(path):
        result = unreal.load_asset(path)
        assert LIB.get_metadata_tag(result, 'FireSampleOwner') == OWNER, path
        return result, False
    result = ASSETS.duplicate_asset(name, FOLDER, source)
    assert result, path
    return result, True


def node(material, cls, x=0, y=0):
    return MEL.create_material_expression(material, cls, x, y)


def connect(source, output, destination, pin):
    assert MEL.connect_material_expressions(source, output, destination, pin)


masters = {}
instances = {}


def fire_material(source):
    """원본 인스턴스의 텍스처·금속·노멀·기존 발광을 복제본에 유지한다."""
    if source.get_path_name() in instances:
        return instances[source.get_path_name()]
    assert isinstance(source, unreal.MaterialInstanceConstant), source
    master = source.get_editor_property('parent')
    assert isinstance(master, unreal.Material), master
    if master.get_path_name() not in masters:
        wrapped, created = duplicate(master, 'M_FireModel_' + master.get_name())
        if created:
            properties = [unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_ROUGHNESS,
                          unreal.MaterialProperty.MP_EMISSIVE_COLOR]
            inputs = {prop: (MEL.get_material_property_input_node(wrapped, prop),
                             MEL.get_material_property_input_node_output_name(wrapped, prop)) for prop in properties}
            assert all(pair[0] for pair in inputs.values()), master.get_path_name()
            call = node(wrapped, unreal.MaterialExpressionMaterialFunctionCall, 400, 0)
            assert call.set_material_function(SCORCH)
            for prop, name in [(properties[0], 'BaseColor'), (properties[1], 'Roughness')]:
                source_node, output = inputs[prop]
                connect(source_node, output, call, name)
            for name, slot in [('BurnAmount', 0), ('Heat', 1), ('Seed', 2)]:
                parameter = node(wrapped, unreal.MaterialExpressionScalarParameter, 0, 500+150*slot)
                parameter.set_editor_property('parameter_name', 'Fire'+name)
                parameter.set_editor_property('default_value', 0)
                parameter.set_editor_property('use_custom_primitive_data', True)
                parameter.set_editor_property('primitive_data_index', slot)
                connect(parameter, '', call, name)
            local = node(wrapped, unreal.MaterialExpressionPreSkinnedPosition, 0, 1000)
            interpolator = node(wrapped, unreal.MaterialExpressionVertexInterpolator, 200, 1000)
            connect(local, '', interpolator, '')
            connect(interpolator, '', call, 'LocalPosition')
            assert MEL.connect_material_property(call, 'ScorchedBaseColor', properties[0])
            assert MEL.connect_material_property(call, 'ScorchedRoughness', properties[1])
            emission = node(wrapped, unreal.MaterialExpressionAdd, 750, 400)
            old_emission, old_output = inputs[properties[2]]
            connect(old_emission, old_output, emission, 'A')
            connect(call, 'EmberEmission', emission, 'B')
            assert MEL.connect_material_property(emission, '', properties[2])
            errors = MEL.recompile_material(wrapped)
            assert not errors, list(errors)
            save(wrapped)
        masters[master.get_path_name()] = wrapped
    result, created = duplicate(source, 'MI_FireModel_' + source.get_name().removeprefix('MI_Sobanggun_'))
    if created:
        MEL.set_material_instance_parent(result, masters[master.get_path_name()])
        MEL.update_material_instance(result)
        for role in ['BaseColorTexture', 'RoughnessTexture', 'NormalTexture', 'MetallicTexture']:
            assert MEL.get_material_instance_texture_parameter_value(source, role) == \
                MEL.get_material_instance_texture_parameter_value(result, role), (result.get_path_name(), role)
        save(result)
    instances[source.get_path_name()] = result
    return result


assert unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
surfaces = [actor for actor in editor.get_all_level_actors() if actor.get_component_by_class(unreal.WFireStateComponent)]
assert len(surfaces) == 13
prop_models = {
    'TEST_FireSource01': ('WoodenBucket', 1.0),
    'TEST_FireSource02': ('EquipmentRack', 0.85),
    'TEST_FireSource03': ('Drum', 1.0),
    'TEST_BurnoutSample': ('NoticeBoard', 0.65),
}
records = []
expected_settings = json.loads((ROOT / 'Saved/FirePresentation/ConfiguredAssets.json').read_text(encoding='utf-8'))
expected_settings = {entry['actor']: entry['fire_settings'] for entry in expected_settings['surfaces']}
for actor in surfaces:
    label = actor.get_actor_label()
    state = actor.get_component_by_class(unreal.WFireStateComponent)
    before = {name: state.get_editor_property(name) for name in expected_settings[label]}
    assert before == expected_settings[label], label
    if label in prop_models:
        model, scale = prop_models[label]
        mesh_path = '/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_' + model
    else:
        assert label.startswith('TEST_FlammableTile'), label
        model = 'FS_DrainSegment' if label.endswith(('10', '11', '12')) else 'FS_PaverStone'
        scale = 2.1
        mesh_path = '/Game/Assets/SobanggunEnvironment/FireStationBase/Mesh/SM_Sobanggun_' + model
    mesh = unreal.load_asset(mesh_path)
    assert isinstance(mesh, unreal.StaticMesh), mesh_path
    body = actor.get_editor_property('body')
    location = actor.get_actor_location()
    bounds = mesh.get_bounding_box()
    actor.modify()
    body.modify()
    body.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    # 제작된 메시의 피벗을 보존한 채 기존 XY 자리에 바닥을 맞춘다.
    actor.set_actor_location(unreal.Vector(location.x, location.y, 0.5-bounds.min.z*scale), False, False)
    materials = []
    for slot in range(len(mesh.get_editor_property('static_materials'))):
        material = fire_material(mesh.get_material(slot))
        body.set_material(slot, material)
        materials.append(material.get_path_name())
    assert before == {name: state.get_editor_property(name) for name in before}, label
    LIB.set_metadata_tag(actor, 'FireModelSample', model)
    records.append({'actor': label, 'model': model, 'mesh': mesh_path, 'scale': scale, 'materials': materials,
                    'fire_settings': before, 'test_only': True})
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
report = {'purpose': '화염·그을림의 형태/재질 비교용 미션 테스트 배치. 최종 가연성 소재 분류가 아님.',
          'actor_count': len(records), 'original_model_assets_modified': False,
          'samples': records, 'manual_play': 'pending user confirmation'}
(ROOT / 'Docs/FireModelSamples.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('FIRE_MODEL_SAMPLES_CONFIGURED '+str(len(records))+' surfaces, '+str(len(instances))+' material variants')
