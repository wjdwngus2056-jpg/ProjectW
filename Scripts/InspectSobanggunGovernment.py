"""저장된 건물 모듈과 조립 블루프린트를 새 Unreal 실행에서 재로드해 검사한다."""
import json
from pathlib import Path
import unreal

PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=json.loads((PROJECT/'Scripts/SobanggunGovernmentManifest.json').read_text(encoding='utf-8'))
ROOT=MANIFEST['destination']
LIB=unreal.EditorAssetLibrary
MATS=unreal.MaterialEditingLibrary
master=unreal.load_asset(MANIFEST['master_material'])
assert isinstance(master,unreal.Material)
assert {str(n) for n in MATS.get_texture_parameter_names(master)}=={
    'BaseColorTexture','RoughnessTexture','NormalTexture','MetallicTexture','EmissiveTexture'}
for prop in (unreal.MaterialProperty.MP_BASE_COLOR,unreal.MaterialProperty.MP_ROUGHNESS,
    unreal.MaterialProperty.MP_NORMAL,unreal.MaterialProperty.MP_METALLIC,unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    assert MATS.get_material_property_input_node(master,prop) is not None,str(prop)
results=[]; expected_paths=set()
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
    assert uv_count==2,ident
    bounds=mesh.get_bounding_box()
    lo,hi=bounds.min,bounds.max
    size=hi-lo
    dimensions=[size.x,size.y,size.z]
    expected=[d*100 for d in item['dimensions_m']]
    # FBX 좌표 변환의 수평 축 교환과 관계없이 실제 크기 및 높이가 유지되는지 확인한다.
    size_error=max(abs(a-b) for a,b in zip(sorted(dimensions[:2])+[dimensions[2]],sorted(expected[:2])+[expected[2]]))
    assert size_error<.1,(ident,dimensions,expected)
    expected_lo=[item['bounds_min_m'][0]*100,-item['bounds_max_m'][1]*100,item['bounds_min_m'][2]*100]
    expected_hi=[item['bounds_max_m'][0]*100,-item['bounds_min_m'][1]*100,item['bounds_max_m'][2]*100]
    assert max(abs(a-b) for a,b in zip([lo.x,lo.y,lo.z,hi.x,hi.y,hi.z],expected_lo+expected_hi))<.1,(ident,'pivot/axis')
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


ASSEMBLIES=json.loads((PROJECT/'Scripts/SobanggunGovernmentAssemblies.json').read_text(encoding='utf-8'))
CATALOG=MANIFEST['module_catalog']
sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
fn=unreal.SubobjectDataBlueprintFunctionLibrary
blueprint_results=[]
for ASSEMBLY,name,cutaway in [(a,'BP_Sobanggun_'+a['key']+('_Cutaway' if c else ''),c) for a in ASSEMBLIES for c in (False,True)]:
    path=ROOT+'/Blueprint/'+name
    bp=unreal.load_asset(path)
    assert isinstance(bp,unreal.Blueprint),path
    assert LIB.get_metadata_tag(bp,'SobanggunImportOwner')==MANIFEST['owner'],path
    assert bp.get_editor_property('status')==unreal.BlueprintStatus.BS_UP_TO_DATE,path
    handles=sub.k2_gather_subobject_data_for_blueprint(bp)
    components={str(fn.get_variable_name(fn.get_data(h))):(h,fn.get_associated_object(fn.get_data(h)))
                for h in handles if fn.is_component(fn.get_data(h))}
    mesh_components={key:value for key,value in components.items() if isinstance(value[1],unreal.StaticMeshComponent)}
    assert set(mesh_components)=={part['name'] for part in ASSEMBLY['parts']},(path,list(mesh_components))
    for group in ASSEMBLY['groups']:
        assert group in components,(path,group)
    hidden_count=0
    for part in ASSEMBLY['parts']:
        handle,component=mesh_components[part['name']]
        assert component.get_editor_property('static_mesh')==unreal.load_asset(CATALOG[part['id']]['mesh']),(path,part['name'])
        location=component.get_editor_property('relative_location')
        x,y,z=part['location_m']
        assert max(abs(a-b) for a,b in zip([location.x,location.y,location.z],[x*100,-y*100,z*100]))<.01,(path,part['name'])
        rotation=component.get_editor_property('relative_rotation')
        assert abs((rotation.yaw+part['yaw_deg']+180)%360-180)<.01,(path,part['name'],rotation.yaw)
        expected_mobility=unreal.ComponentMobility.MOVABLE if part['movable'] else unreal.ComponentMobility.STATIC
        assert component.get_editor_property('mobility')==expected_mobility,(path,part['name'])
        parent=fn.get_parent_handle(fn.get_data(handle))
        assert str(fn.get_variable_name(fn.get_data(parent)))==part['group'],(path,part['name'],'parent')
        hidden=cutaway and part['group'] in ASSEMBLY['cutaway_hidden_groups']
        assert component.get_editor_property('visible')==(not hidden),(path,part['name'],'visible')
        assert component.get_editor_property('hidden_in_game')==hidden,(path,part['name'],'hidden_in_game')
        hidden_count+=int(hidden)
        no_collision=hidden or part['id']=='MH_Bracket'
        expected_enabled=unreal.CollisionEnabled.NO_COLLISION if no_collision else unreal.CollisionEnabled.QUERY_AND_PHYSICS
        assert component.get_collision_enabled()==expected_enabled,(path,part['name'],'collision_enabled')
        # BlockAll의 Camera 응답만 바꾸면 엔진은 프로필 이름을 Custom으로 저장한다.
        expected_profile='NoCollision' if no_collision else 'Custom'
        assert str(component.get_collision_profile_name())==expected_profile,(path,part['name'],'collision')
        assert component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA)==unreal.CollisionResponseType.ECR_IGNORE,(path,part['name'],'camera')
        if not no_collision:
            for channel in (unreal.CollisionChannel.ECC_PAWN,unreal.CollisionChannel.ECC_PLAYER_CHARACTER,unreal.CollisionChannel.ECC_WORLD_DYNAMIC):
                assert component.get_collision_response_to_channel(channel)==unreal.CollisionResponseType.ECR_BLOCK,(path,part['name'],str(channel))
    expected_paths.add(path)
    blueprint_results.append({'path':path,'pass':True,'mesh_components':len(mesh_components),
                              'groups':len(ASSEMBLY['groups']),'hidden_components':hidden_count,'cutaway':cutaway})
    unreal.log('SIDEWING_BLUEPRINT_VERIFIED '+path)

actual_paths={path.split('.')[0] for path in LIB.list_assets(ROOT,recursive=True,include_folder=False)}
assert actual_paths==expected_paths,{'unexpected':list(actual_paths-expected_paths),'missing':list(expected_paths-actual_paths)}
report={'pass':True,'engine':unreal.SystemLibrary.get_engine_version(),'destination':ROOT,'mesh_count':len(results),
    'texture_count':sum(len(item['textures']) for item in results),'material_instances':len(results),'master_materials':0,'shared_master_material':MANIFEST['master_material'],
    'total_assets':len(actual_paths),'total_triangles':sum(item['triangles'] for item in results),
    'blueprints':blueprint_results,'assembly_mesh_components':sum(len(a['parts']) for a in ASSEMBLIES),'maximum_size_error_cm':max(item['maximum_size_error_cm'] for item in results),'assets':results,
    'scope':'새 Unreal 프로세스에서 저장 에셋을 재로드해 검증. 레벨 배치 및 플레이 테스트는 수행하지 않음.'}
out=PROJECT/'Saved/SobanggunGovernmentImport'; out.mkdir(parents=True,exist_ok=True)
(out/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('SOBANGGUN_IMPORT_VERIFIED '+str(len(results))+' models, '+str(len(actual_paths))+' assets')
