"""저장된 관청 모델을 새 Unreal 실행에서 읽어 크기·삼각형·충돌·재질 연결을 확인한다."""
import json
from pathlib import Path
import unreal

PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=json.loads((PROJECT/'Scripts/SobanggunPropsManifest.json').read_text(encoding='utf-8'))
ROOT=MANIFEST['destination']
LIB=unreal.EditorAssetLibrary
MATS=unreal.MaterialEditingLibrary
master=unreal.load_asset(ROOT+'/Material/M_SobanggunProps')
assert isinstance(master,unreal.Material)
assert {str(n) for n in MATS.get_texture_parameter_names(master)}=={
    'BaseColorTexture','RoughnessTexture','NormalTexture','MetallicTexture','EmissiveTexture'}
for prop in (unreal.MaterialProperty.MP_BASE_COLOR,unreal.MaterialProperty.MP_ROUGHNESS,
    unreal.MaterialProperty.MP_NORMAL,unreal.MaterialProperty.MP_METALLIC,unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    assert MATS.get_material_property_input_node(master,prop) is not None,str(prop)
results=[]; expected_paths={master.get_path_name().split('.')[0]}
for item in MANIFEST['assets']:
    ident=item['id']
    mesh_path=ROOT+'/Mesh/SM_Sobanggun_'+ident
    material_path=ROOT+'/Material/MI_Sobanggun_'+ident
    mesh=unreal.load_asset(mesh_path); instance=unreal.load_asset(material_path)
    assert isinstance(mesh,unreal.StaticMesh),mesh_path
    assert isinstance(instance,unreal.MaterialInstanceConstant),material_path
    assert instance.get_editor_property('parent')==master,ident
    assert len(mesh.get_editor_property('static_materials'))==1 and mesh.get_material(0)==instance,ident
    assert mesh.get_num_triangles(0)==item['triangles'],(ident,mesh.get_num_triangles(0),item['triangles'])
    body=mesh.get_editor_property('body_setup')
    aggregate=body.get_editor_property('agg_geom') if body else None
    collision_count=sum(len(aggregate.get_editor_property(field)) for field in ('sphere_elems','box_elems','sphyl_elems','convex_elems')) if aggregate else 0
    assert collision_count==item['collision_hulls'],(ident,collision_count,item['collision_hulls'])
    uv_count=mesh.get_num_tex_coords(0)
    assert uv_count>=1,ident
    bounds=mesh.get_bounding_box()
    lo,hi=bounds.min,bounds.max
    size=hi-lo
    dimensions=[size.x,size.y,size.z]
    expected=[d*100 for d in item['dimensions_m']]
    # FBX 좌표 변환의 수평 축 교환과 관계없이 실제 크기 및 높이가 유지되는지 확인한다.
    size_error=max(abs(a-b) for a,b in zip(sorted(dimensions[:2])+[dimensions[2]],sorted(expected[:2])+[expected[2]]))
    assert size_error<.1,(ident,dimensions,expected)
    texture_results={}
    for role in item['textures']:
        path=ROOT+'/Texture/T_Sobanggun_'+ident+'_'+role
        texture=unreal.load_asset(path)
        assert isinstance(texture,unreal.Texture2D),path
        assert MATS.get_material_instance_texture_parameter_value(instance,role+'Texture')==texture,(ident,role)
        srgb=texture.get_editor_property('srgb')
        assert srgb==(role in ('BaseColor','Emissive')),(ident,role,srgb)
        compression=texture.get_editor_property('compression_settings')
        if role=='Normal':
            assert compression==unreal.TextureCompressionSettings.TC_NORMALMAP
            assert not texture.get_editor_property('flip_green_channel')
        elif role in ('Roughness','Metallic'): assert compression==unreal.TextureCompressionSettings.TC_MASKS
        texture_results[role]={'path':path,'srgb':srgb,'compression':str(compression)}
        expected_paths.add(path)
    for parameter,value in [('UseMetallicMask',1.0 if 'Metallic' in item['textures'] else 0.0),
        ('EmissiveStrength',1.0 if 'Emissive' in item['textures'] else 0.0)]:
        assert abs(MATS.get_material_instance_scalar_parameter_value(instance,parameter)-value)<.0001,(ident,parameter)
    assert LIB.get_metadata_tag(mesh,'SourceFBXSHA256')==item['fbx_sha256'],ident
    expected_paths.update((mesh_path,material_path))
    result={'id':ident,'name_ko':item['name_ko'],'pass':True,'mesh':mesh_path,'material':material_path,
        'triangles':mesh.get_num_triangles(0),'vertices':mesh.get_num_vertices(0),'uv_channels':uv_count,
        'collision_hulls':collision_count,'dimensions_cm':dimensions,'bounds_min_cm':[lo.x,lo.y,lo.z],
        'bounds_max_cm':[hi.x,hi.y,hi.z],'maximum_size_error_cm':size_error,'textures':texture_results}
    results.append(result)
    unreal.log('SOBANGGUN_VERIFIED '+json.dumps(result,ensure_ascii=False))
actual_paths={path.split('.')[0] for path in LIB.list_assets(ROOT,recursive=True,include_folder=False)}
assert actual_paths==expected_paths,{'unexpected':list(actual_paths-expected_paths),'missing':list(expected_paths-actual_paths)}
report={'pass':True,'engine':unreal.SystemLibrary.get_engine_version(),'destination':ROOT,'mesh_count':len(results),
    'texture_count':sum(len(item['textures']) for item in results),'material_instances':len(results),'master_materials':1,
    'total_assets':len(actual_paths),'total_triangles':sum(item['triangles'] for item in results),
    'maximum_size_error_cm':max(item['maximum_size_error_cm'] for item in results),'assets':results,
    'scope':'새 Unreal 프로세스에서 저장 에셋을 재로드해 검증. 레벨 배치 및 플레이 테스트는 수행하지 않음.'}
out=PROJECT/'Saved/SobanggunPropsImport'; out.mkdir(parents=True,exist_ok=True)
(out/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('SOBANGGUN_IMPORT_VERIFIED '+str(len(results))+' models, '+str(len(actual_paths))+' assets')
