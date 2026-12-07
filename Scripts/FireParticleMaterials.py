"""화염 플립북·연기·불티 머티리얼. 경량 Niagara의 DynamicParameter.X를 나이로 읽는다."""
import unreal

BASE = '/Game/Actors/Fire'
MEL = unreal.MaterialEditingLibrary

FLAME_CODE = '''
float fade = smoothstep(0.0,0.045,Age) * (1.0-smoothstep(0.82,1.0,Age));
float shape = smoothstep(0.035,0.23,FlameAlpha);
float heat = pow(saturate(dot(FlameRGB,float3(0.24,0.65,0.11))*1.6),0.7);
float3 color = lerp(float3(1.0,0.10,0.008),float3(1.0,0.46,0.025),smoothstep(0.22,0.38,heat));
color = lerp(color,float3(1.0,0.9,0.3),smoothstep(0.65,0.82,heat));
return float4(color*Brightness*Tint.rgb, shape*fade*Tint.a);
'''
SMOKE_CODE = '''
float2 p = (UV-0.5)*2.0;
p.x += sin(p.y*5.0-T*1.6)*0.10;
float shape = saturate(1.0-dot(p,p));
float fade = smoothstep(0.0,0.18,Age)*(1.0-smoothstep(0.45,1.0,Age));
return float4(float3(0.075,0.065,0.06)*Tint.rgb, shape*shape*fade*Tint.a*0.16);
'''
EMBER_CODE = '''
float2 p=(UV-0.5)*2.0;
float shape=saturate(1.0-dot(p,p));
return float4(float3(3.0,0.65,0.045)*Tint.rgb, shape*shape*saturate(1.0-Age)*Tint.a);
'''


def configure():
    flame_texture = unreal.load_asset(BASE + '/Textures/T_Flame02_16x4')
    assert flame_texture

    def material(name, code, flipbook=False, additive=False):
        path = BASE + '/Materials/' + name
        obj = unreal.load_asset(path)
        if obj:
            assert unreal.EditorAssetLibrary.get_metadata_tag(obj, 'FirePresentationVersion') in ['1','2','3'], path
        else:
            obj = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, BASE + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
        assert obj
        obj.modify()
        for node in list(MEL.get_material_expressions(obj)):
            MEL.delete_material_expression(obj, node)
        obj.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE if additive else unreal.BlendMode.BLEND_TRANSLUCENT)
        obj.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        obj.set_editor_property('two_sided', True)
        obj.set_editor_property('used_with_niagara_sprites', True)

        def expression(cls, x, y):
            return MEL.create_material_expression(obj, cls, x, y)

        def connect(source, output, target, pin):
            assert MEL.connect_material_expressions(source, output, target, pin), (name, output, pin)

        age = expression(unreal.MaterialExpressionDynamicParameter, -650, 40)
        age.set_editor_property('param_names', ['FireAge', 'UnusedY', 'UnusedZ', 'UnusedW'])
        age.set_editor_property('default_value', unreal.LinearColor(0.5,0,0,0))
        age.set_editor_property('parameter_index', 0)
        tint = expression(unreal.MaterialExpressionParticleColor, -650, 240)
        inputs = ['FlameRGB','FlameAlpha','Brightness','Age','Tint'] if flipbook else ['UV','T','Age','Tint']
        shader = expression(unreal.MaterialExpressionCustom, -200, 0)
        shader.set_editor_property('description', '64-frame fire silhouette with three warm color bands' if flipbook else name)
        shader.set_editor_property('code', code)
        shader.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
        custom_inputs = []
        for key in inputs:
            entry = unreal.CustomInput()
            entry.set_editor_property('input_name', key)
            custom_inputs.append(entry)
        shader.set_editor_property('inputs', custom_inputs)
        # 이름 변경 직후 출력 이름 캐시가 갱신되지 않는 에디터 경로에서도 X(첫 출력)를 연결한다.
        connect(age, '', shader, 'Age')
        connect(tint, 'RGBA', shader, 'Tint')
        if flipbook:
            sample = expression(unreal.MaterialExpressionParticleSubUV, -650, -220)
            sample.set_editor_property('texture', flame_texture)
            sample.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            connect(sample, 'RGB', shader, 'FlameRGB')
            connect(sample, 'A', shader, 'FlameAlpha')
            brightness = expression(unreal.MaterialExpressionScalarParameter, -650, -400)
            brightness.set_editor_property('parameter_name', 'FlameBrightness')
            brightness.set_editor_property('default_value', 2.0)
            connect(brightness, '', shader, 'Brightness')
        else:
            connect(expression(unreal.MaterialExpressionTextureCoordinate, -650, -150), '', shader, 'UV')
            connect(expression(unreal.MaterialExpressionTime, -650, -280), '', shader, 'T')

        def mask(rgb):
            node = expression(unreal.MaterialExpressionComponentMask, 200, 0 if rgb else 200)
            for key in ['r','g','b']:
                node.set_editor_property(key, rgb)
            node.set_editor_property('a', not rgb)
            connect(shader, '', node, '')
            return node

        assert MEL.connect_material_property(mask(True), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        depth = expression(unreal.MaterialExpressionDepthFade, 420, 200)
        depth.set_editor_property('fade_distance_default', 6)
        connect(mask(False), '', depth, 'Opacity')
        assert MEL.connect_material_property(depth, '', unreal.MaterialProperty.MP_OPACITY)
        MEL.recompile_material(obj)
        unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FirePresentationVersion', '3')
        unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FireAgeSource', 'DynamicParameter0.X')
        assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)
        return obj

    return (material('M_FireFlame', FLAME_CODE, flipbook=True),
            material('M_FireSmoke', SMOKE_CODE), material('M_FireEmber', EMBER_CODE, additive=True))
