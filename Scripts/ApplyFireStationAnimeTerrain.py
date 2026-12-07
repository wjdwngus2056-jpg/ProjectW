"""새 전용 경로에 바닥/판석을 임포트하고 석축 단차 배치를 적용한다."""
import unreal,json,importlib.util
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')
SPEC=json.loads((OUT/'Spec.json').read_text(encoding='utf-8'));ROOT=SPEC['root'];OWNER=SPEC['owner']
L=unreal.EditorAssetLibrary;M=unreal.MaterialEditingLibrary;T=unreal.AssetToolsHelpers.get_asset_tools()

def own(obj):L.set_metadata_tag(obj,'SobanggunImportOwner',OWNER);return obj
def save(obj):assert L.save_loaded_asset(obj,only_if_is_dirty=False)
def material(name,cls=unreal.Material,factory=None):
    path=ROOT+'/Material/'+name;obj=unreal.load_asset(path) if L.does_asset_exist(path) else None
    if obj:assert L.get_metadata_tag(obj,'SobanggunImportOwner')==OWNER,path
    return own(obj or T.create_asset(name,ROOT+'/Material',cls,factory or unreal.MaterialFactoryNew()))
def node(mat,cls,x,y,**kw):
    obj=M.create_material_expression(mat,cls,x,y)
    for k,v in kw.items():obj.set_editor_property(k,v)
    return obj
def link(a,b,pin='',out=''):assert M.connect_material_expressions(a,out,b,pin)
def constant(mat,value,prop):
    n=node(mat,unreal.MaterialExpressionConstant,0,0,r=value);M.connect_material_property(n,'',prop)

def prepare():
    for folder in ('Texture','Material','Mesh'):L.make_directory(ROOT+'/'+folder)
    textures={}
    for stem in ('HeightPacked','GroundColor','SoilNormal'):
        name='T_Anime_'+stem;path=ROOT+'/Texture/'+name
        if L.does_asset_exist(path):assert L.get_metadata_tag(unreal.load_asset(path),'SobanggunImportOwner')==OWNER
        task=unreal.AssetImportTask()
        for k,v in {'filename':str(OUT/(stem+'.png')),'destination_path':ROOT+'/Texture','destination_name':name,'automated':True,'replace_existing':True,'save':False}.items():task.set_editor_property(k,v)
        T.import_asset_tasks([task]);tex=unreal.load_asset(path);assert tex;own(tex);tex.set_editor_property('srgb',stem=='GroundColor')
        if stem=='SoilNormal':tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        else:
            tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP if stem=='HeightPacked' else unreal.TextureCompressionSettings.TC_BC7)
            tex.set_editor_property('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS);tex.set_editor_property('never_stream',True)
            tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
        if stem=='HeightPacked':tex.set_editor_property('filter',unreal.TextureFilter.TF_NEAREST)
        save(tex);textures[stem]=tex
    brush=material('M_AnimeHeightImport');M.delete_all_material_expressions(brush);brush.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    sample=node(brush,unreal.MaterialExpressionTextureSample,-200,0,texture=textures['HeightPacked'],sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR);M.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR);M.recompile_material(brush);save(brush)
    ground=material('M_AnimeCourtyard');M.delete_all_material_expressions(ground)
    position=node(ground,unreal.MaterialExpressionWorldPosition,-1000,0);xy=node(ground,unreal.MaterialExpressionComponentMask,-850,0,r=True,g=True,b=False,a=False);link(position,xy)
    divide=node(ground,unreal.MaterialExpressionDivide,-700,0,const_b=12600.);link(xy,divide,'A');offset=node(ground,unreal.MaterialExpressionAdd,-550,0,const_b=.5);link(divide,offset,'A')
    color=node(ground,unreal.MaterialExpressionTextureSample,-300,0,texture=textures['GroundColor']);link(offset,color,'UVs');M.connect_material_property(color,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    uv=node(ground,unreal.MaterialExpressionDivide,-700,250,const_b=100.);link(xy,uv,'A');normal=node(ground,unreal.MaterialExpressionTextureSample,-300,250,texture=textures['SoilNormal'],sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL);link(uv,normal,'UVs');M.connect_material_property(normal,'RGB',unreal.MaterialProperty.MP_NORMAL)
    constant(ground,.91,unreal.MaterialProperty.MP_ROUGHNESS);constant(ground,.16,unreal.MaterialProperty.MP_SPECULAR);M.recompile_material(ground);save(ground)
    paver=material('M_AnimePaver');M.delete_all_material_expressions(paver)
    vertex=node(paver,unreal.MaterialExpressionVertexColor,-600,0);tint=node(paver,unreal.MaterialExpressionVectorParameter,-600,200,parameter_name='StoneColor',default_value=unreal.LinearColor(.105,.112,.103,1));mul=node(paver,unreal.MaterialExpressionMultiply,-200,0);link(vertex,mul,'A');link(tint,mul,'B');M.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    constant(paver,.88,unreal.MaterialProperty.MP_ROUGHNESS);constant(paver,.2,unreal.MaterialProperty.MP_SPECULAR);M.recompile_material(paver);save(paver)
    variable='Interchange.FeatureFlags.Import.Enable';old=unreal.SystemLibrary.get_console_variable_bool_value(variable);unreal.SystemLibrary.execute_console_command(None,variable+' 0')
    imported=[]
    try:
        for i,item in enumerate(json.loads((OUT/'Pavers.json').read_text(encoding='utf-8'))['assets']):
            instance=material('MI_'+item['id'],unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew());M.set_material_instance_parent(instance,paver)
            factor=[.98,1.02,.95,1.,1.035][i];M.set_material_instance_vector_parameter_value(instance,'StoneColor',unreal.LinearColor(.105*factor,.112*factor,.103*factor,1));M.update_material_instance(instance);save(instance)
            name='SM_Sobanggun_'+item['id'];path=ROOT+'/Mesh/'+name
            if L.does_asset_exist(path):assert L.get_metadata_tag(unreal.load_asset(path),'SobanggunImportOwner')==OWNER
            options=unreal.FbxImportUI()
            for k,v in {'automated_import_should_detect_type':False,'import_mesh':True,'import_as_skeletal':False,'import_materials':False,'import_textures':False,'override_full_name':True,'mesh_type_to_import':unreal.FBXImportType.FBXIT_STATIC_MESH}.items():options.set_editor_property(k,v)
            data=options.static_mesh_import_data
            for k,v in {'combine_meshes':False,'auto_generate_collision':False,'one_convex_hull_per_ucx':True,'convert_scene':True,'convert_scene_unit':True,'force_front_x_axis':False,'transform_vertex_to_absolute':True,'bake_pivot_in_vertex':False,'generate_lightmap_u_vs':True,'build_nanite':False,'normal_import_method':unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,'vertex_color_import_option':unreal.VertexColorImportOption.REPLACE}.items():data.set_editor_property(k,v)
            task=unreal.AssetImportTask()
            for k,v in {'filename':item['fbx'],'destination_path':ROOT+'/Mesh','destination_name':name,'automated':True,'replace_existing':True,'save':False,'factory':unreal.FbxFactory(),'options':options}.items():task.set_editor_property(k,v)
            T.import_asset_tasks([task]);mesh=unreal.load_asset(path);assert mesh;own(mesh);mesh.set_material(0,instance);L.set_metadata_tag(mesh,'SobanggunModelId',item['id']);L.set_metadata_tag(mesh,'SourceFBXSHA256',item['fbx_sha256']);save(mesh)
            imported.append({'id':item['id'],'triangles':mesh.get_num_triangles(0),'material_slots':len(mesh.get_editor_property('static_materials'))})
    finally:unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))
    (OUT/'ImportReport.json').write_text(json.dumps({'pass':True,'assets':imported,'root':ROOT},indent=2),encoding='utf-8');unreal.log('ANIME_TERRACE_ASSETS_READY')
    return brush,ground

def apply(brush,ground):
    spec=importlib.util.spec_from_file_location('courtyard_application',P/'Scripts/ApplyFireStationCourtyard.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    module.OUT=OUT;module.SPEC=SPEC;module.ROOT=ROOT;module.OWNER=OWNER
    # 기존 공유 마스터는 읽기 전용으로 참조하고 새 MI만 만든다.
    master=unreal.load_asset('/Game/Assets/SobanggunEnvironment/CourtyardReworkV001/Material/M_CourtyardSurface');assert master
    layout=module.apply(brush,ground,master)
    E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in E.get_all_level_actors():
        if not actor.get_actor_label().startswith('SG_Courtyard_Paver_'):continue
        c=actor.static_mesh_component;mesh=c.get_editor_property('static_mesh');c.set_material(0,mesh.get_material(0))
    unreal.log('ANIME_TERRACE_LAYOUT_APPLIED');return layout
