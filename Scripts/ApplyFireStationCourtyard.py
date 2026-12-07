"""실제 Landscape와 마당 배치를 갱신한다. 이전 커밋이 참조하는 에셋은 변경하지 않는다."""
import unreal,json,hashlib
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001')
SPEC=json.loads((OUT/'Spec.json').read_text(encoding='utf-8'));ROOT=SPEC['root'];OWNER=SPEC['owner']
LIB=unreal.EditorAssetLibrary;M=unreal.MaterialEditingLibrary;TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
def own(obj):LIB.set_metadata_tag(obj,'SobanggunImportOwner',OWNER);return obj
def save(obj):assert LIB.save_loaded_asset(obj,only_if_is_dirty=False)
def asset(name,cls,factory):
    path=ROOT+'/Material/'+name;obj=unreal.load_asset(path) if LIB.does_asset_exist(path) else None
    if obj:assert LIB.get_metadata_tag(obj,'SobanggunImportOwner')==OWNER,path
    return own(obj or TOOLS.create_asset(name,ROOT+'/Material',cls,factory))
def expression(mat,cls,x,y,**properties):
    node=M.create_material_expression(mat,cls,x,y)
    for k,v in properties.items():node.set_editor_property(k,v)
    return node
def link(a,b,pin='',out=''):assert M.connect_material_expressions(a,out,b,pin)
def sample(mat,texture,x,y,kind=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,uv=None):
    node=expression(mat,unreal.MaterialExpressionTextureSample,x,y,texture=texture,sampler_type=kind)
    if uv:link(uv,node,'UVs')
    return node
def prepare():
    for folder in ('Texture','Material'):LIB.make_directory(ROOT+'/'+folder)
    textures={}
    names=['HeightPacked','SurfaceMasks','MacroVariation','Black']+[role+suffix for role in ('Soil','Gravel','Rock') for suffix in ('Color','Normal','Rough')]
    for stem in names:
        file=OUT/(stem+'.png')
        name='T_Courtyard_'+file.stem;path=ROOT+'/Texture/'+name
        if LIB.does_asset_exist(path):assert LIB.get_metadata_tag(unreal.load_asset(path),'SobanggunImportOwner')==OWNER,path
        task=unreal.AssetImportTask()
        for k,v in {'filename':str(file),'destination_path':ROOT+'/Texture','destination_name':name,'automated':True,'replace_existing':True,'save':False}.items():task.set_editor_property(k,v)
        TOOLS.import_asset_tasks([task]);tex=unreal.load_asset(path);assert tex
        color=file.stem.endswith('Color') or file.stem=='Black';tex.set_editor_property('srgb',color)
        if file.stem.endswith('Normal'):tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif file.stem=='HeightPacked':
            tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP);tex.set_editor_property('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS);tex.set_editor_property('filter',unreal.TextureFilter.TF_NEAREST);tex.set_editor_property('never_stream',True)
        elif not color:tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        if file.stem in ('HeightPacked','SurfaceMasks','MacroVariation'):
            tex.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
        own(tex);save(tex);textures[file.stem]=tex
    # 렌더 타깃용 높이 데이터는 감마 변환 없이 RG에 16bit를 나눠 쓴다.
    brush=asset('M_CourtyardHeightImport',unreal.Material,unreal.MaterialFactoryNew());M.delete_all_material_expressions(brush)
    brush.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    s=sample(brush,textures['HeightPacked'],0,0,unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR);M.connect_material_property(s,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR);M.recompile_material(brush);save(brush)
    mat=asset('M_CourtyardLandscape',unreal.Material,unreal.MaterialFactoryNew());M.delete_all_material_expressions(mat)
    wp=expression(mat,unreal.MaterialExpressionWorldPosition,-1500,0);xy=expression(mat,unreal.MaterialExpressionComponentMask,-1350,0,r=True,g=True,b=False,a=False);link(wp,xy)
    div=expression(mat,unreal.MaterialExpressionDivide,-1180,0,const_b=12600);link(xy,div,'A');offset=expression(mat,unreal.MaterialExpressionAdd,-1000,0,const_b=.5);link(div,offset,'A')
    uv=expression(mat,unreal.MaterialExpressionDivide,-1150,450,const_b=200);link(xy,uv,'A')
    mask=sample(mat,textures['SurfaceMasks'],-800,0,unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,offset)
    var=sample(mat,textures['MacroVariation'],-800,-220,unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,offset)
    channels={}
    for row,role in enumerate(('Soil','Gravel','Rock')):
        channels[role]={}
        for col,(suffix,kind,out) in enumerate([('Color',unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,'RGB'),('Normal',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,'RGB'),('Rough',unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,'R')]):channels[role][suffix]=(sample(mat,textures[role+suffix],-800+col*240,300+row*300,kind,uv),out)
    def lerp(a,b,alpha,alpha_out,x,y):
        n=expression(mat,unreal.MaterialExpressionLinearInterpolate,x,y);link(a[0],n,'A',a[1]);link(b[0],n,'B',b[1]);link(alpha,n,'Alpha',alpha_out);return n,''
    for suffix,prop in [('Color',unreal.MaterialProperty.MP_BASE_COLOR),('Normal',unreal.MaterialProperty.MP_NORMAL),('Rough',unreal.MaterialProperty.MP_ROUGHNESS)]:
        a=lerp(channels['Soil'][suffix],channels['Gravel'][suffix],mask,'R',100,200)
        a=lerp(a,channels['Rock'][suffix],mask,'B',300,200)
        if suffix=='Color':
            wet=expression(mat,unreal.MaterialExpressionMultiply,80,700,const_b=.48);link(channels['Soil']['Color'][0],wet,'A','RGB');a=lerp(a,(wet,''),mask,'G',500,200)
            tint=expression(mat,unreal.MaterialExpressionMultiply,700,100);link(a[0],tint,'A',a[1]);link(var,tint,'B','RGB');a=tint,''
        elif suffix=='Rough':
            wet=expression(mat,unreal.MaterialExpressionConstant,80,900,r=.53);a=lerp(a,(wet,''),mask,'G',500,700)
        else:
            norm=expression(mat,unreal.MaterialExpressionNormalize,500,500);link(a[0],norm);a=norm,''
        M.connect_material_property(a[0],a[1],prop)
    M.recompile_material(mat);save(mat)
    # 인스턴스의 표면 색만 조정하는 새 부모. 기존 공유 마스터 및 텍스처는 그대로 둔다.
    master=asset('M_CourtyardSurface',unreal.Material,unreal.MaterialFactoryNew());M.delete_all_material_expressions(master)
    nodes={}
    for row,(role,kind,default) in enumerate([('BaseColor',unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,textures['SoilColor']),('Normal',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,textures['SoilNormal']),('Roughness',unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,textures['SoilRough']),('Metallic',unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,textures['SoilRough']),('Emissive',unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,textures['Black'])]):nodes[role]=expression(master,unreal.MaterialExpressionTextureSampleParameter2D,-700,row*200,texture=default,parameter_name=role+'Texture',sampler_type=kind)
    tint=expression(master,unreal.MaterialExpressionVectorParameter,-400,-100,parameter_name='ColorTint',default_value=unreal.LinearColor(1,1,1,1));mul=expression(master,unreal.MaterialExpressionMultiply,-100,0);link(nodes['BaseColor'],mul,'A','RGB');link(tint,mul,'B');M.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    for role,prop in [('Normal',unreal.MaterialProperty.MP_NORMAL),('Roughness',unreal.MaterialProperty.MP_ROUGHNESS)]:M.connect_material_property(nodes[role],'RGB' if role=='Normal' else 'R',prop)
    for role,param,prop in [('Metallic','UseMetallicMask',unreal.MaterialProperty.MP_METALLIC),('Emissive','EmissiveStrength',unreal.MaterialProperty.MP_EMISSIVE_COLOR)]:
        scalar=expression(master,unreal.MaterialExpressionScalarParameter,-400,700,parameter_name=param,default_value=0);multiply=expression(master,unreal.MaterialExpressionMultiply,-100,700);link(nodes[role],multiply,'A','R' if role=='Metallic' else 'RGB');link(scalar,multiply,'B');M.connect_material_property(multiply,'',prop)
    M.recompile_material(master);save(master);unreal.log('COURTYARD_ASSETS_READY')
    return brush,mat,master
def apply(brush,material,master):
    layout=json.loads((OUT/'Layout.json').read_text(encoding='utf-8'));E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    assert world and world.get_name()=='L_Prototype_FireStation'
    actors=list(E.get_all_level_actors());by_label={a.get_actor_label():a for a in actors};land=by_label[layout['landscape']['label']]
    assets={}
    for item in layout['items']:
        if item['asset'] not in assets:assets[item['asset']]=LIB.load_blueprint_class(item['asset']) if item['kind']=='blueprint' else unreal.load_asset(item['asset'])
        assert assets[item['asset']],item['asset']
    # 8bit 채널을 감마 변환 없이 RT에 그려 엔진의 표준 높이 가져오기를 사용한다.
    rt=unreal.RenderingLibrary.create_render_target2d(world,253,253,unreal.TextureRenderTargetFormat.RTF_RGBA32F)
    unreal.RenderingLibrary.draw_material_to_render_target(world,rt,brush)
    assert land.landscape_import_heightmap_from_render_target(rt,True,0),'Landscape height import failed'
    land.set_editor_property('landscape_material',material)
    existing_names={label:by_label[label].get_name() for label in ('SG_MainHall','SG_EquipmentWing','SG_CrewWing','SG_GatePavilion')}
    properties={}
    for cls,keys in [(unreal.WMissionPanel,('mission_id','interaction_distance')),(unreal.WPortal,('destination_level','use_selected_mission','interaction_distance'))]:
        actor=next(a for a in actors if isinstance(a,cls));properties[actor.get_name()]={k:str(actor.get_editor_property(k)) for k in keys}
    gm=world.get_world_settings().get_editor_property('default_game_mode');materials={};created=[]
    def surface(mesh,original):
        ident=LIB.get_metadata_tag(mesh,'SobanggunModelId');kind='roof' if any(k in ident for k in ('RoofBay','RoofEnd','RoofCorner','GableEnd')) else 'stone' if ident.startswith('ENV_') or any(k in ident for k in ('FoundationBay','PaverStone','StonePier','PavingBay')) else None
        if not kind:return None
        key=(ident,kind)
        if key in materials:return materials[key]
        instance=asset('MI_Courtyard_'+ident,unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew());M.set_material_instance_parent(instance,master)
        for role in ('BaseColor','Normal','Roughness','Metallic','Emissive'):
            texture=M.get_material_instance_texture_parameter_value(original,role+'Texture')
            if texture:M.set_material_instance_texture_parameter_value(instance,role+'Texture',texture)
        for param in ('UseMetallicMask','EmissiveStrength'):M.set_material_instance_scalar_parameter_value(instance,param,M.get_material_instance_scalar_parameter_value(original,param))
        M.set_material_instance_vector_parameter_value(instance,'ColorTint',unreal.LinearColor(*((.46,.51,.57,1) if kind=='roof' else (.58,.61,.64,1))));M.update_material_instance(instance);save(instance);materials[key]=instance;return instance
    for item in layout['items']:
        actor=by_label.get(item['label'])
        if actor:assert layout['owner_tag'] in [str(t) for t in actor.tags]
        else:actor=E.spawn_actor_from_class(assets[item['asset']] if item['kind']=='blueprint' else unreal.StaticMeshActor,unreal.Vector(*item['location']));actor.set_actor_label(item['label']);created.append(item['label'])
        actor.tags=[unreal.Name(layout['owner_tag']),unreal.Name(OWNER)];actor.set_folder_path(item['folder']);actor.set_actor_location(unreal.Vector(*item['location']),False,False)
        p,y,r=item['rotation'];actor.set_actor_rotation(unreal.Rotator(pitch=p,yaw=y,roll=r),False);actor.set_actor_scale3d(unreal.Vector(*item['scale']))
        if item['kind']=='mesh':
            c=actor.static_mesh_component;c.set_static_mesh(assets[item['asset']]);c.set_mobility(unreal.ComponentMobility.STATIC);c.set_collision_profile_name('BlockAll' if item['solid'] else 'NoCollision');c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE)
        for component in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh=component.get_editor_property('static_mesh')
            if not mesh:continue
            original=mesh.get_material(0)
            if not original:continue
            replacement=surface(mesh,original)
            if replacement:component.set_material(0,replacement)
    keep={i['label'] for i in layout['items']};removed=[]
    for actor in actors:
        if layout['owner_tag'] in [str(t) for t in actor.tags] and actor.get_actor_label() not in keep:removed.append(actor.get_actor_label());assert E.destroy_actor(actor)
    for key,cls in [('mission_panel',unreal.WMissionPanel),('portal',unreal.WPortal),('player_start',unreal.PlayerStart)]:
        actor=next(a for a in actors if isinstance(a,cls));actor.set_actor_location(unreal.Vector(*layout['functions'][key]),False,False)
    by_name={a.get_name():a for a in E.get_all_level_actors()}
    for name,values in properties.items():
        for key,value in values.items():assert str(by_name[name].get_editor_property(key))==value,(name,key)
    assert world.get_world_settings().get_editor_property('default_game_mode')==gm
    for label,name in existing_names.items():assert by_label[label].get_name()==name
    E.set_selected_level_actors([])
    (P/'Scripts/FireStationModelLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
    report={'pass':True,'actual_landscape_updated':True,'old_assets_modified':False,'new_asset_root':ROOT,'created':created,'removed':removed,'preserved_building_actors':existing_names,'functional_settings':properties,'surface_instances':len(materials),'model_actors':len(layout['items']),'rollback_commit':'6bbeffa'}
    (OUT/'ApplyReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');unreal.log('COURTYARD_LAYOUT_APPLIED')
    return layout
