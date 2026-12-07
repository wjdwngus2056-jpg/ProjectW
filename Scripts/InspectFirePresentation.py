"""저장된 화염 에셋·미션 연결만 확인한다. 발화·진압·플레이는 실행하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
system = unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop')
description = unreal.WFireAssetBuilder.describe_fire_system(system)
assert 'Ready=1 Emitters=3' in description, description
assert description.count('Lightweight=1') == 3, description
assert description.count('Executable=1,Spawns=1,Lifetime=') == 3, description
assert 'FlameRate=12.0 SmokeRate=4.0' in description, description
for name in ['M_FireFlame','M_FireSmoke','M_FireEmber']:
    particle = unreal.load_asset('/Game/Actors/Fire/Materials/' + name)
    nodes = unreal.MaterialEditingLibrary.get_material_expressions(particle)
    assert not any(isinstance(node, unreal.MaterialExpressionParticleRelativeTime) for node in nodes), name
    assert any(isinstance(node, unreal.MaterialExpressionDynamicParameter) for node in nodes), name
    assert unreal.EditorAssetLibrary.get_metadata_tag(particle, 'FireAgeSource') == 'DynamicParameter0.X', name
function = unreal.load_asset('/Game/Actors/Fire/Materials/MF_FireScorch')
expressions = unreal.MaterialEditingLibrary.get_material_function_expressions(function)
outputs = [node for node in expressions if isinstance(node, unreal.MaterialExpressionFunctionOutput)]
inputs = [node for node in expressions if isinstance(node, unreal.MaterialExpressionFunctionInput)]
assert len(outputs) == 3 and len(inputs) == 6, (len(outputs), len(inputs), len(expressions))
assert {str(output.get_editor_property('output_name')) for output in outputs} == {'ScorchedBaseColor','ScorchedRoughness','EmberEmission'}
assert unreal.load_asset('/Game/Actors/Fire/Textures/T_Flame02_16x4')
noise_texture = unreal.load_asset('/Game/Actors/Fire/Textures/T_BurnNoise')
assert noise_texture and not noise_texture.get_editor_property('srgb')
surface = unreal.load_asset('/Game/Actors/Fire/Materials/M_FireSurface')
parameters = [node for node in unreal.MaterialEditingLibrary.get_material_expressions(surface)
              if isinstance(node, unreal.MaterialExpressionScalarParameter)
              and str(node.get_editor_property('parameter_name')) == 'BurnAmount']
assert len(parameters) == 1
assert parameters[0].get_editor_property('use_custom_primitive_data')
assert parameters[0].get_editor_property('primitive_data_index') == 0
for name, slot in [('SurfaceHeat',1),('BurnPatternSeed',2)]:
    matching = [node for node in unreal.MaterialEditingLibrary.get_material_expressions(surface)
                if isinstance(node, unreal.MaterialExpressionScalarParameter)
                and str(node.get_editor_property('parameter_name')) == name]
    assert len(matching) == 1 and matching[0].get_editor_property('use_custom_primitive_data')
    assert matching[0].get_editor_property('primitive_data_index') == slot
assert unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
surfaces = [actor for actor in editor.get_all_level_actors() if actor.get_component_by_class(unreal.WFireStateComponent)]
assert len(surfaces) == 13
expected = json.loads((root / 'Saved/FirePresentation/ConfiguredAssets.json').read_text(encoding='utf-8'))
settings = {entry['actor']: entry['fire_settings'] for entry in expected['surfaces']}
sample_report = json.loads((root / 'Docs/FireModelSamples.json').read_text(encoding='utf-8')) if (root / 'Docs/FireModelSamples.json').exists() else None
samples = {entry['actor']:entry for entry in sample_report['samples']} if sample_report else {}
for actor in surfaces:
    state = actor.get_component_by_class(unreal.WFireStateComponent)
    actual = {name: state.get_editor_property(name) for name in settings[actor.get_actor_label()]}
    assert actual == settings[actor.get_actor_label()], actor.get_actor_label()
    presentation = actor.get_component_by_class(unreal.WFirePresentationComponent)
    assert presentation.get_editor_property('flame_system') == system
    assert actor.get_editor_property('flame_effect').get_asset() == system
    assert str(actor.get_editor_property('body').get_material(0).get_path_name()).startswith('/Game/Actors/Fire/Materials/')
    if samples:
        body = actor.get_editor_property('body')
        sample = samples[actor.get_actor_label()]
        assert body.get_editor_property('static_mesh').get_path_name().split('.')[0] == sample['mesh']
        assert [body.get_material(index).get_path_name() for index in range(body.get_num_materials())] == sample['materials']
report = {'system': system.get_path_name(), 'description': description,
          'function_expressions': len(expressions), 'flammable_surfaces': len(surfaces),
          'fire_settings_preserved': True, 'cpd_indices': [0,1,2],
          'flipbook_grid': [16,4], 'flipbook_frames': 64, 'model_samples': len(samples),
          'manual_play': 'pending user confirmation', 'performance_profile': 'not measured'}
(root / 'Docs/FirePresentationValidation.json').write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
unreal.log('FIRE_PRESENTATION_RELOADED ' + json.dumps(report, ensure_ascii=False))
