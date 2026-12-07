"""완성된 관청 모델 17종만 전용 Assets 하위 폴더에 임포트하고 PBR 재질을 연결한다.

UE 5.8 PythonScript commandlet 또는 에디터 Python에서 실행한다.
목업 맵/액터, 게임플레이 데이터 및 프로젝트 플러그인 설정은 수정하지 않는다.
"""
import json
from pathlib import Path
import unreal

PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=json.loads((PROJECT/'Scripts/SobanggunPropsManifest.json').read_text(encoding='utf-8'))
ROOT=MANIFEST['destination']
OWNER=MANIFEST['owner']
AUDIT=PROJECT/'Saved/SobanggunPropsImport'
AUDIT.mkdir(parents=True,exist_ok=True)
LIB=unreal.EditorAssetLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
MATS=unreal.MaterialEditingLibrary
TEXTURES={}

def own(obj):
    LIB.set_metadata_tag(obj,'SobanggunImportOwner',OWNER)
    return obj

def ensure_owned(path):
    if LIB.does_asset_exist(path):
        obj=unreal.load_asset(path)
        assert LIB.get_metadata_tag(obj,'SobanggunImportOwner')==OWNER, '다른 작업의 에셋은 덮어쓰지 않습니다: '+path
        return obj
    return None

def save(obj):
    assert LIB.save_loaded_asset(obj,only_if_is_dirty=False),obj.get_path_name()

def import_task(filename,destination,name,factory,options=None):
    # 자동 FBX 재질/텍스처 생성을 막고, 명시한 이름과 저장 위치만 사용한다.
    task=unreal.AssetImportTask()
    for key,value in {'filename':filename,'destination_path':destination,'destination_name':name,
        'automated':True,'replace_existing':True,'replace_existing_settings':True,'save':False,'factory':factory}.items():
        task.set_editor_property(key,value)
    if options is not None: task.set_editor_property('options',options)
    return task

def import_textures():
    tasks=[]; entries=[]
    for item in MANIFEST['assets']:
        textures={}; TEXTURES[item['id']]=textures
        for key,filename in item['textures'].items():
            name='T_Sobanggun_'+item['id']+'_'+key
            path=ROOT+'/Texture/'+name
            ensure_owned(path)
            task=import_task(filename,ROOT+'/Texture',name,unreal.TextureFactory())
            tasks.append(task); entries.append((item,key,path,task))
    TOOLS.import_asset_tasks(tasks)
    for item,key,path,task in entries:
        texture=unreal.load_asset(path)
        assert isinstance(texture,unreal.Texture2D),(path,list(task.imported_object_paths))
        own(texture)
        texture.set_editor_property('srgb',key in ('BaseColor','Emissive'))
        if key=='Normal':
            texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
            texture.set_editor_property('flip_green_channel',False)
        elif key in ('Roughness','Metallic'):
            texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        else:
            texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_DEFAULT)
        LIB.set_metadata_tag(texture,'SobanggunModelId',item['id'])
        LIB.set_metadata_tag(texture,'TextureRole',key)
        TEXTURES[item['id']][key]=texture
        save(texture)
    unreal.log('SOBANGGUN_TEXTURES_IMPORTED '+str(len(entries)))

def make_master():
    path=ROOT+'/Material/M_SobanggunProps'
    master=ensure_owned(path)
    if master is None:
        master=TOOLS.create_asset('M_SobanggunProps',ROOT+'/Material',unreal.Material,unreal.MaterialFactoryNew())
    own(master)
    MATS.delete_all_material_expressions(master)
    defaults={key:next(maps[key] for maps in TEXTURES.values() if key in maps) for key in ('BaseColor','Roughness','Normal','Metallic','Emissive')}
    nodes={}
    for index,key in enumerate(('BaseColor','Roughness','Normal','Metallic','Emissive')):
        node=MATS.create_material_expression(master,unreal.MaterialExpressionTextureSampleParameter2D,-700,index*230)
        node.set_editor_property('parameter_name',key+'Texture')
        node.set_editor_property('texture',defaults[key])
        sampler=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if key=='Normal' else (
            unreal.MaterialSamplerType.SAMPLERTYPE_MASKS if key in ('Roughness','Metallic') else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        node.set_editor_property('sampler_type',sampler)
        nodes[key]=node
    for key,output,prop in [('BaseColor','RGB',unreal.MaterialProperty.MP_BASE_COLOR),
        ('Roughness','R',unreal.MaterialProperty.MP_ROUGHNESS),('Normal','RGB',unreal.MaterialProperty.MP_NORMAL)]:
        assert MATS.connect_material_property(nodes[key],output,prop)
    for index,key,parameter,prop in [(0,'Metallic','UseMetallicMask',unreal.MaterialProperty.MP_METALLIC),
        (1,'Emissive','EmissiveStrength',unreal.MaterialProperty.MP_EMISSIVE_COLOR)]:
        strength=MATS.create_material_expression(master,unreal.MaterialExpressionScalarParameter,-420,730+index*230)
        strength.set_editor_property('parameter_name',parameter)
        strength.set_editor_property('default_value',0.0)
        multiply=MATS.create_material_expression(master,unreal.MaterialExpressionMultiply,-180,700+index*230)
        assert MATS.connect_material_expressions(nodes[key],'R' if key=='Metallic' else 'RGB',multiply,'A')
        assert MATS.connect_material_expressions(strength,'',multiply,'B')
        assert MATS.connect_material_property(multiply,'',prop)
    master.set_editor_property('two_sided',False)
    MATS.layout_material_expressions(master)
    errors=MATS.recompile_material(master)
    assert not errors,list(errors)
    save(master)
    return master

def make_instances(master):
    result={}
    for item in MANIFEST['assets']:
        name='MI_Sobanggun_'+item['id']
        path=ROOT+'/Material/'+name
        instance=ensure_owned(path)
        if instance is None: instance=TOOLS.create_asset(name,ROOT+'/Material',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        own(instance)
        MATS.set_material_instance_parent(instance,master)
        for key,texture in TEXTURES[item['id']].items():
            # 설치된 UE 5.8 구현은 적용 뒤에도 false를 반환하므로 실제 저장값을 읽어 검증한다.
            MATS.set_material_instance_texture_parameter_value(instance,key+'Texture',texture)
            assert MATS.get_material_instance_texture_parameter_value(instance,key+'Texture')==texture,(name,key)
        for parameter,value in [('UseMetallicMask',1.0 if 'Metallic' in item['textures'] else 0.0),
            ('EmissiveStrength',1.0 if 'Emissive' in item['textures'] else 0.0)]:
            MATS.set_material_instance_scalar_parameter_value(instance,parameter,value)
            assert abs(MATS.get_material_instance_scalar_parameter_value(instance,parameter)-value)<.0001,(name,parameter)
        MATS.update_material_instance(instance)
        LIB.set_metadata_tag(instance,'SobanggunModelId',item['id'])
        save(instance)
        result[item['id']]=instance
    return result

def import_meshes(instances):
    imported=[]
    for item in MANIFEST['assets']:
        name='SM_Sobanggun_'+item['id']
        path=ROOT+'/Mesh/'+name
        ensure_owned(path)
        options=unreal.FbxImportUI()
        for key,value in {'automated_import_should_detect_type':False,'import_mesh':True,'import_as_skeletal':False,
            'import_materials':False,'import_textures':False,'override_full_name':True,
            'mesh_type_to_import':unreal.FBXImportType.FBXIT_STATIC_MESH}.items(): options.set_editor_property(key,value)
        data=options.static_mesh_import_data
        for key,value in {'combine_meshes':False,'auto_generate_collision':False,'one_convex_hull_per_ucx':True,
            'convert_scene':True,'convert_scene_unit':True,'force_front_x_axis':False,'transform_vertex_to_absolute':True,
            'bake_pivot_in_vertex':False,'import_uniform_scale':1.0,'generate_lightmap_u_vs':True,'build_nanite':False,
            'normal_import_method':unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items(): data.set_editor_property(key,value)
        task=import_task(item['fbx'],ROOT+'/Mesh',name,unreal.FbxFactory(),options)
        TOOLS.import_asset_tasks([task])
        mesh=unreal.load_asset(path)
        assert isinstance(mesh,unreal.StaticMesh),(path,list(task.imported_object_paths))
        own(mesh)
        # 무창 commandlet에서는 StaticMeshEditorSubsystem이 생성되지 않아 메시 속성을 직접 읽는다.
        assert len(mesh.get_editor_property('static_materials'))==1,path
        mesh.set_material(0,instances[item['id']])
        mesh.set_editor_property('light_map_resolution',128)
        LIB.set_metadata_tag(mesh,'SobanggunModelId',item['id'])
        LIB.set_metadata_tag(mesh,'SourceFBXSHA256',item['fbx_sha256'])
        LIB.set_metadata_tag(mesh,'SourceTriangles',str(item['triangles']))
        LIB.set_metadata_tag(mesh,'ModelingNote',item['note'])
        save(mesh)
        imported.append(path)
        unreal.log('SOBANGGUN_MESH_IMPORTED '+item['id'])
    return imported

def main():
    assert len(MANIFEST['assets'])==17
    # 비소유 기존 에셋을 보호한 뒤 새 전용 폴더에서만 작업한다.
    if LIB.does_directory_exist(ROOT):
        for path in LIB.list_assets(ROOT,recursive=True,include_folder=False): ensure_owned(path)
    for folder in ('Mesh','Material','Texture'): LIB.make_directory(ROOT+'/'+folder)
    # UCX/원점/명시 이름을 제어하는 FbxFactory 경로를 이 실행 동안만 선택한다.
    variable='Interchange.FeatureFlags.Import.Enable'
    old=unreal.SystemLibrary.get_console_variable_bool_value(variable)
    unreal.SystemLibrary.execute_console_command(None,variable+' 0')
    try:
        import_textures()
        master=make_master()
        instances=make_instances(master)
        paths=import_meshes(instances)
        report={'pass':True,'engine':unreal.SystemLibrary.get_engine_version(),'destination':ROOT,
            'mesh_count':len(paths),'material_instances':len(instances),'master_materials':1,
            'texture_count':sum(len(maps) for maps in TEXTURES.values()),'meshes':paths,
            'scope':'완성 모델 17종만 임포트. 기존 레벨/액터/게임플레이 및 플러그인 설정은 변경하지 않음.'}
        (AUDIT/'ImportReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
        unreal.log('SOBANGGUN_IMPORT_COMPLETE '+json.dumps(report,ensure_ascii=False))
    finally:
        unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))

if __name__=='__main__':
    main()
