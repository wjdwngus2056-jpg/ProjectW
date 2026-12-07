"""작은 관청 건물의 모듈 16종을 임포트하고 조립 블루프린트를 만든다.

UE 5.8 PythonScript commandlet 또는 에디터 Python에서 실행한다.
목업 맵/액터, 게임플레이 데이터 및 프로젝트 플러그인 설정은 수정하지 않는다.
"""
import json
from pathlib import Path
import unreal

PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=json.loads((PROJECT/'Scripts/SobanggunSideWingManifest.json').read_text(encoding='utf-8'))
ROOT=MANIFEST['destination']
OWNER=MANIFEST['owner']
AUDIT=PROJECT/'Saved/SobanggunSideWingImport'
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


ASSEMBLY=json.loads((PROJECT/'Scripts/SobanggunSideWingAssembly.json').read_text(encoding='utf-8'))
BLUEPRINTS=[('BP_Sobanggun_SideWing',False),('BP_Sobanggun_SideWing_Cutaway',True)]

def make_blueprint(name,cutaway):
    path=ROOT+'/Blueprint/'+name
    existing=ensure_owned(path)
    if existing is not None:
        # 재실행할 때도 사용자가 편집한 컴포넌트를 보존한다.
        return path
    factory=unreal.BlueprintFactory()
    factory.set_editor_property('parent_class',unreal.Actor)
    bp=TOOLS.create_asset(name,ROOT+'/Blueprint',unreal.Blueprint,factory)
    assert isinstance(bp,unreal.Blueprint),path
    own(bp)
    sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    fn=unreal.SubobjectDataBlueprintFunctionLibrary
    handles=sub.k2_gather_subobject_data_for_blueprint(bp)
    root=next(h for h in handles if fn.is_root_component(fn.get_data(h)))
    root_obj=fn.get_associated_object(fn.get_data(root))
    root_obj.set_editor_property('mobility',unreal.ComponentMobility.STATIC)

    def add(parent,cls,label):
        params=unreal.AddNewSubobjectParams(parent_handle=parent,new_class=cls,blueprint_context=bp)
        handle,reason=sub.add_new_subobject(params=params)
        assert fn.is_handle_valid(handle),(label,str(reason))
        assert sub.rename_subobject(handle,unreal.Text(label)),label
        return handle,fn.get_associated_object(fn.get_data(handle))

    groups={}
    for group in ASSEMBLY['groups']:
        handle,component=add(root,unreal.SceneComponent,group)
        component.set_editor_property('mobility',unreal.ComponentMobility.STATIC)
        groups[group]=handle
    for part in ASSEMBLY['parts']:
        handle,component=add(groups[part['group']],unreal.StaticMeshComponent,part['name'])
        component.set_editor_property('static_mesh',unreal.load_asset(ROOT+'/Mesh/SM_Sobanggun_'+part['id']))
        x,y,z=part['location_m']
        component.set_editor_property('relative_location',unreal.Vector(x*100,-y*100,z*100))
        component.set_editor_property('relative_rotation',unreal.Rotator(pitch=0,yaw=-part['yaw_deg'],roll=0))
        component.set_editor_property('mobility',unreal.ComponentMobility.MOVABLE if part['movable'] else unreal.ComponentMobility.STATIC)
        component.set_editor_property('component_tags',[unreal.Name('SobanggunSideWing'),unreal.Name(part['id']),unreal.Name(part['group'])])
        hidden=cutaway and part['group'] in ('Roof','WallsFront','Doors')
        component.set_editor_property('visible',not hidden)
        component.set_editor_property('hidden_in_game',hidden)
        component.set_collision_profile_name('NoCollision' if hidden or part['id']=='SW_EaveBracket' else 'BlockAll')
        component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE)
    LIB.set_metadata_tag(bp,'SobanggunAssembly','SideWing_ThreeBay_v001')
    LIB.set_metadata_tag(bp,'AssemblyMeshComponents',str(len(ASSEMBLY['parts'])))
    LIB.set_metadata_tag(bp,'ReviewCutaway',str(cutaway))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert bp.get_editor_property('status')==unreal.BlueprintStatus.BS_UP_TO_DATE,(path,str(bp.get_editor_property('status')))
    save(bp)
    unreal.log('SIDEWING_BLUEPRINT_SAVED '+path)
    return path

def main():
    assert len(MANIFEST['assets'])==16 and len(ASSEMBLY['parts'])==60
    if LIB.does_directory_exist(ROOT):
        for path in LIB.list_assets(ROOT,recursive=True,include_folder=False): ensure_owned(path)
    for folder in ('Mesh','Material','Texture','Blueprint'): LIB.make_directory(ROOT+'/'+folder)
    master=unreal.load_asset(MANIFEST['master_material'])
    assert isinstance(master,unreal.Material),MANIFEST['master_material']
    variable='Interchange.FeatureFlags.Import.Enable'
    old=unreal.SystemLibrary.get_console_variable_bool_value(variable)
    unreal.SystemLibrary.execute_console_command(None,variable+' 0')
    try:
        import_textures()
        instances=make_instances(master)
        paths=import_meshes(instances)
        blueprints=[make_blueprint(name,cutaway) for name,cutaway in BLUEPRINTS]
        report={'pass':True,'engine':unreal.SystemLibrary.get_engine_version(),'destination':ROOT,
            'mesh_count':len(paths),'material_instances':len(instances),'master_materials':0,
            'shared_master_material':MANIFEST['master_material'],
            'texture_count':sum(len(maps) for maps in TEXTURES.values()),'meshes':paths,'blueprints':blueprints,
            'scope':'16종 모듈과 60개 부품의 조립/단면 블루프린트 생성. 기존 맵 및 액터는 변경하지 않음.'}
        (AUDIT/'ImportReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
        unreal.log('SIDEWING_IMPORT_COMPLETE '+json.dumps(report,ensure_ascii=False))
    finally:
        unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))

main()
