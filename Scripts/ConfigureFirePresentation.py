"""공용 화염·그을림을 기존 미션의 가연성 대상에 연결한다. 배치·게임 규칙은 보존한다."""
import json
import shutil
import sys
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
BASE = '/Game/Actors/Fire'
VERSION = '3'
MEL = unreal.MaterialEditingLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
PURPOSE = '공용 경량 화염·연기·불티 및 CPD 그을림. 미션의 기존 발화·스킬 진압 경로에서 직접 확인.'


def backup(relative):
    source = ROOT / relative
    target = ROOT / 'Saved/FirePresentation/Before' / relative
    if source.exists() and not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)


for relative in [
    'Content/Level/L_Prototype_Mission.umap',
    'Content/Actors/WorldObjects/Fire/Prototype/BP_TestFireSource.uasset',
    'Content/Actors/WorldObjects/Fire/Prototype/BP_TestFlammableTile.uasset',
]:
    backup(relative)


def asset(path, cls, factory):
    obj = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if obj:
        assert isinstance(obj, cls), (path, obj.get_class())
        assert unreal.EditorAssetLibrary.get_metadata_tag(obj, 'FirePresentationVersion') in ['1', '2', VERSION], \
            f'작성 도구가 소유하지 않는 기존 에셋은 변경하지 않음: {path}'
    else:
        folder, name = path.rsplit('/', 1)
        obj = ASSETS.create_asset(name, folder, cls, factory)
        assert obj, path
        unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FirePresentationVersion', VERSION)
    obj.modify()
    return obj


def save(obj):
    unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FirePresentationVersion', VERSION)
    unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FirePresentationPurpose', PURPOSE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False), obj.get_path_name()


def expression(owner, cls, x=0, y=0):
    if isinstance(owner, unreal.MaterialFunction):
        return MEL.create_material_expression_in_function(owner, cls, x, y)
    return MEL.create_material_expression(owner, cls, x, y)


def connect(source, output, destination, pin):
    assert MEL.connect_material_expressions(source, output, destination, pin), \
        (source.get_class(), output, destination.get_class(), pin)


def custom(owner, code, inputs, x=0, y=0):
    node = expression(owner, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property('code', code)
    node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom_inputs = []
    for name in inputs:
        entry = unreal.CustomInput()
        entry.set_editor_property('input_name', name)
        custom_inputs.append(entry)
    node.set_editor_property('inputs', custom_inputs)
    node.set_editor_property('description', 'Fire presentation: inexpensive texture-free mask')
    return node


def mask(owner, source, rgb):
    node = expression(owner, unreal.MaterialExpressionComponentMask, 300, 0 if rgb else 200)
    for channel in ['r', 'g', 'b']:
        node.set_editor_property(channel, rgb)
    node.set_editor_property('a', not rgb)
    connect(source, '', node, '')
    return node


def import_texture(name, filename, masks=False):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(ROOT / 'SourceArt/Fire' / filename))
    task.set_editor_property('destination_path', BASE + '/Textures')
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    ASSETS.import_asset_tasks([task])
    texture = unreal.load_asset(BASE + '/Textures/' + name)
    assert isinstance(texture, unreal.Texture2D)
    texture.set_editor_property('srgb', False)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS if masks else unreal.TextureCompressionSettings.TC_DEFAULT)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP if masks else unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_WRAP if masks else unreal.TextureAddress.TA_CLAMP)
    save(texture)
    return texture


flame_texture = import_texture('T_Flame02_16x4', 'T_Flame02_16x4.png')
noise_texture = import_texture('T_BurnNoise', 'T_BurnNoise.png', True)


# 원본 머티리얼의 색·거칠기를 입력으로 받아 탄 영역만 혼합한다. 별도 메시 패스가 없다.
scorch = asset(BASE + '/Materials/MF_FireScorch', unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
# 순회 중 배열이 바뀌는 DeleteAll API 대신 복사된 목록으로 삭제한다.
for old_expression in list(MEL.get_material_function_expressions(scorch)):
    MEL.delete_material_expression_in_function(scorch, old_expression)
scorch.set_editor_property('description', '누적 연소율과 로컬 위치로 원래 표면에 그을림을 혼합. BurnAmount=0에서 원본 유지.')
input_types = [unreal.FunctionInputType.FUNCTION_INPUT_VECTOR3,
               unreal.FunctionInputType.FUNCTION_INPUT_SCALAR,
               unreal.FunctionInputType.FUNCTION_INPUT_SCALAR,
               unreal.FunctionInputType.FUNCTION_INPUT_VECTOR3,
               unreal.FunctionInputType.FUNCTION_INPUT_SCALAR,
               unreal.FunctionInputType.FUNCTION_INPUT_SCALAR]
function_inputs = []
for index, (name, input_type) in enumerate(zip(['BaseColor', 'Roughness', 'BurnAmount', 'LocalPosition', 'Heat', 'Seed'], input_types)):
    node = expression(scorch, unreal.MaterialExpressionFunctionInput, -550, index * 180)
    node.set_editor_property('input_name', name)
    node.set_editor_property('input_type', input_type)
    node.set_editor_property('sort_priority', index)
    function_inputs.append(node)
scorch_code = '''
float3 p = LocalPosition * NoiseScale;
float2 offset = frac(float2(Seed*17.137, Seed*43.719));
float3 normal = normalize(cross(ddx(LocalPosition), ddy(LocalPosition)) + 0.00001);
float3 weights = pow(abs(normal), 4);
weights /= max(weights.x+weights.y+weights.z, 0.00001);
float3 noise = Texture2DSample(NoiseTex, NoiseTexSampler, p.yz+offset).rgb*weights.x
             + Texture2DSample(NoiseTex, NoiseTexSampler, p.xz+offset+0.37).rgb*weights.y
             + Texture2DSample(NoiseTex, NoiseTexSampler, p.xy+offset+0.71).rgb*weights.z;
float n = saturate(noise.r*0.84 + noise.g*0.16);
float burn = saturate(BurnAmount);
float progress = pow(burn,0.65)*1.20-0.10;
float m = smoothstep(n-0.025,n+0.025,progress) * saturate(burn*40.0);
float front = saturate(1.0-abs(progress-n)/0.075) * saturate(burn*40.0);
float3 charred = float3(0.012,0.009,0.007) + noise.g*0.018;
float pulse = 0.88+0.12*sin(Time*8.0+Seed*19.0+noise.g*6.0);
EmberEmission = float3(1.0,0.055,0.003) * (front + noise.b*m*0.25)
               * saturate(Heat) * GlowStrength * pulse;
return float4(lerp(BaseColor, charred, m), lerp(Roughness, 0.94, m));
'''
mix = custom(scorch, scorch_code, ['BaseColor', 'Roughness', 'BurnAmount', 'LocalPosition', 'Heat', 'Seed', 'NoiseTex', 'NoiseScale', 'GlowStrength', 'Time'], -150, 0)
emission = unreal.CustomOutput()
emission.set_editor_property('output_name', 'EmberEmission')
emission.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
mix.set_editor_property('additional_outputs', [emission])
for node, name in zip(function_inputs, ['BaseColor', 'Roughness', 'BurnAmount', 'LocalPosition', 'Heat', 'Seed']):
    connect(node, '', mix, name)
texture_object = expression(scorch, unreal.MaterialExpressionTextureObjectParameter, -550, 1100)
texture_object.set_editor_property('parameter_name', 'BurnNoiseTexture')
texture_object.set_editor_property('texture', noise_texture)
texture_object.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
connect(texture_object, '', mix, 'NoiseTex')
time = expression(scorch, unreal.MaterialExpressionTime, -550, 1650)
connect(time, '', mix, 'Time')
for index, (name, value, pin) in enumerate([('ScorchNoiseScale', 1.0/140, 'NoiseScale'), ('EmberBrightness', 6.0, 'GlowStrength')]):
    parameter = expression(scorch, unreal.MaterialExpressionScalarParameter, -550, 1250+150*index)
    parameter.set_editor_property('parameter_name', name)
    parameter.set_editor_property('default_value', value)
    connect(parameter, '', mix, pin)
for index, (name, rgb) in enumerate([('ScorchedBaseColor', True), ('ScorchedRoughness', False)]):
    output = expression(scorch, unreal.MaterialExpressionFunctionOutput, 550, index * 200)
    output.set_editor_property('output_name', name)
    output.set_editor_property('sort_priority', index)
    connect(mask(scorch, mix, rgb), '', output, '')
glow_output = expression(scorch, unreal.MaterialExpressionFunctionOutput, 550, 400)
glow_output.set_editor_property('output_name', 'EmberEmission')
glow_output.set_editor_property('sort_priority', 2)
connect(mix, 'EmberEmission', glow_output, '')
MEL.update_material_function(scorch)
save(scorch)

surface = asset(BASE + '/Materials/M_FireSurface', unreal.Material, unreal.MaterialFactoryNew())
for old_expression in list(MEL.get_material_expressions(surface)):
    MEL.delete_material_expression(surface, old_expression)
base_color = expression(surface, unreal.MaterialExpressionVectorParameter, -600, -100)
base_color.set_editor_property('parameter_name', 'BaseColor')
base_color.set_editor_property('default_value', unreal.LinearColor(0.28, 0.11, 0.025, 1))
roughness = expression(surface, unreal.MaterialExpressionScalarParameter, -600, 50)
roughness.set_editor_property('parameter_name', 'Roughness')
roughness.set_editor_property('default_value', 0.65)
burn = expression(surface, unreal.MaterialExpressionScalarParameter, -600, 200)
burn.set_editor_property('parameter_name', 'BurnAmount')
burn.set_editor_property('default_value', 0)
burn.set_editor_property('use_custom_primitive_data', True)
burn.set_editor_property('primitive_data_index', 0)
heat = expression(surface, unreal.MaterialExpressionScalarParameter, -600, 520)
heat.set_editor_property('parameter_name', 'SurfaceHeat')
heat.set_editor_property('default_value', 0)
heat.set_editor_property('use_custom_primitive_data', True)
heat.set_editor_property('primitive_data_index', 1)
seed = expression(surface, unreal.MaterialExpressionScalarParameter, -600, 690)
seed.set_editor_property('parameter_name', 'BurnPatternSeed')
seed.set_editor_property('default_value', 0)
seed.set_editor_property('use_custom_primitive_data', True)
seed.set_editor_property('primitive_data_index', 2)
position = expression(surface, unreal.MaterialExpressionPreSkinnedPosition, -600, 350)
# 스킨 이전 위치는 정점 단계에서 읽어 픽셀 단계로 보간한다.
local_position = expression(surface, unreal.MaterialExpressionVertexInterpolator, -350, 350)
connect(position, '', local_position, '')
call = expression(surface, unreal.MaterialExpressionMaterialFunctionCall, -150, 0)
call.set_material_function(scorch)
for node, name in [(base_color, 'BaseColor'), (roughness, 'Roughness'), (burn, 'BurnAmount'), (local_position, 'LocalPosition'), (heat, 'Heat'), (seed, 'Seed')]:
    connect(node, '', call, name)
assert MEL.connect_material_property(call, 'ScorchedBaseColor', unreal.MaterialProperty.MP_BASE_COLOR)
assert MEL.connect_material_property(call, 'ScorchedRoughness', unreal.MaterialProperty.MP_ROUGHNESS)
assert MEL.connect_material_property(call, 'EmberEmission', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(surface)
save(surface)


def instance(name, color, roughness_value):
    obj = asset(BASE + '/Materials/' + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(obj, surface)
    # UE 5.8의 이 두 setter는 정상 갱신 뒤에도 false를 반환하므로 실제 저장값으로 확인한다.
    MEL.set_material_instance_vector_parameter_value(obj, 'BaseColor', unreal.LinearColor(*color, 1))
    MEL.set_material_instance_scalar_parameter_value(obj, 'Roughness', roughness_value)
    MEL.update_material_instance(obj)
    actual_color = MEL.get_material_instance_vector_parameter_value(obj, 'BaseColor')
    assert all(abs(getattr(actual_color, channel) - value) < 0.0001 for channel, value in zip(['r', 'g', 'b'], color))
    assert abs(MEL.get_material_instance_scalar_parameter_value(obj, 'Roughness') - roughness_value) < 0.0001
    save(obj)
    return obj


wood = instance('MI_FireWood', (0.28, 0.11, 0.025), 0.65)
tile_material = instance('MI_FireGround', (0.24, 0.18, 0.11), 0.8)

sys.path.insert(0, str(ROOT / 'Scripts'))
from FireParticleMaterials import configure as configure_particle_materials
flame_mat, smoke_mat, ember_mat = configure_particle_materials()
effect_type = asset(BASE + '/VFX/NET_Fire', unreal.NiagaraEffectType, unreal.NiagaraEffectTypeFactoryNew())
system_path = BASE + '/VFX/NS_FireLoop'
if not unreal.EditorAssetLibrary.does_asset_exist(system_path):
    template = unreal.load_asset('/Niagara/DefaultAssets/Templates/Systems/MinimalLightweight')
    assert template
    folder, name = system_path.rsplit('/', 1)
    system = ASSETS.duplicate_asset(name, folder, template)
    assert system
    unreal.EditorAssetLibrary.set_metadata_tag(system, 'FirePresentationVersion', VERSION)
else:
    system = asset(system_path, unreal.NiagaraSystem, None)
assert unreal.WFireAssetBuilder.build_fire_system(system, flame_mat, smoke_mat, ember_mat, effect_type)
save(effect_type)
save(system)
description = unreal.WFireAssetBuilder.describe_fire_system(system)
assert 'Ready=1 Emitters=3' in description, description

# 기존 BP와 미션의 지정 화재만 연결하며 원본 재 표현·실제 충돌·수치·위치는 보존한다.
for bp_path, material in [('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFireSource', wood),
                          ('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFlammableTile', tile_material)]:
    bp = unreal.load_asset(bp_path)
    bp.modify()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.get_editor_property('fire_presentation').set_editor_property('flame_system', system)
    cdo.get_editor_property('flame_effect').set_asset(system)
    cdo.get_editor_property('body').set_material(0, material)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)

assert unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors = editor.get_all_level_actors()
surfaces = [actor for actor in actors if actor.get_component_by_class(unreal.WFireStateComponent)]
assert len(surfaces) == 13, len(surfaces)
records = []
for actor in surfaces:
    assert actor.get_actor_label().startswith(('TEST_FireSource', 'TEST_FlammableTile', 'TEST_BurnoutSample')), actor.get_actor_label()
    state = actor.get_component_by_class(unreal.WFireStateComponent)
    before = {name: state.get_editor_property(name) for name in
              ['maximum_intensity', 'maximum_burn_resistance', 'burn_resistance_loss_per_second', 'reignition_delay', 'starts_burning']}
    actor.modify()
    presentation = actor.get_component_by_class(unreal.WFirePresentationComponent)
    assert presentation, actor.get_actor_label()
    presentation.set_editor_property('flame_system', system)
    actor.get_editor_property('flame_effect').set_asset(system)
    body = actor.get_editor_property('body')
    body.set_material(0, tile_material if actor.get_editor_property('ground_tile') else wood)
    tags = [str(tag) for tag in body.get_editor_property('component_tags')]
    body.set_editor_property('component_tags', list(dict.fromkeys(tags + ['Fire.Surface'])))
    for prop in ['flame_visual', 'ash_visual']:
        visual = actor.get_editor_property(prop)
        tags = [str(tag) for tag in visual.get_editor_property('component_tags')]
        visual.set_editor_property('component_tags', list(dict.fromkeys(tags + ['Fire.Ignore'])))
    effect = actor.get_editor_property('flame_effect')
    tags = [str(tag) for tag in effect.get_editor_property('component_tags')]
    effect.set_editor_property('component_tags', list(dict.fromkeys(tags + ['Fire.Flame'])))
    after = {name: state.get_editor_property(name) for name in before}
    assert before == after, actor.get_actor_label()
    records.append({'actor': actor.get_actor_label(), 'fire_settings': before, 'material': body.get_material(0).get_path_name()})
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
report = {'system': system.get_path_name(), 'description': description,
          'surfaces': records, 'burn_update_interval': 0.1, 'cpd_index': 0,
          'manual_play': 'pending: one editor play window for the user; no automated gameplay or packaging'}
(ROOT / 'Saved/FirePresentation').mkdir(parents=True, exist_ok=True)
(ROOT / 'Saved/FirePresentation/ConfiguredAssets.json').write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
unreal.log('FIRE_PRESENTATION_CONFIGURED ' + description + ' Surfaces=' + str(len(records)))
