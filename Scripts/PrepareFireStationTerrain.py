"""기존 승인 모델을 건드리지 않고 새 석축/계단과 Landscape 지표 재질만 임포트한다."""
import unreal, json, sys, hashlib, importlib.util
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve()
OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
manifest=json.loads((OUT/'TerrainAssets.json').read_text(encoding='utf-8'))
for a in manifest['assets']:
    a['fbx_sha256']=hashlib.sha256(Path(a['fbx']).read_bytes()).hexdigest()
    a['note']='Landscape 단차용 불규칙 석축/높이 15cm 디딤돌. 기존 승인 재질 제작 방식 재사용.'
spec=importlib.util.spec_from_file_location('terrain_import',str(P/'Scripts/ImportSobanggunProps.py'))
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
module.MANIFEST=manifest;module.ROOT=manifest['destination'];module.OWNER=manifest['owner'];module.AUDIT=OUT
for folder in ('Mesh','Material','Texture'):unreal.EditorAssetLibrary.make_directory(module.ROOT+'/'+folder)
unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.Enable 0')
module.import_textures()
master=unreal.load_asset('/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps')
meshes=module.import_meshes(module.make_instances(master))

T=unreal.AssetImportTask()
for k,v in {'filename':str(OUT/'T_FS_TerrainMacro.png'),'destination_path':module.ROOT+'/Texture','destination_name':'T_FS_TerrainMacro','automated':True,'replace_existing':True,'save':True}.items():T.set_editor_property(k,v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([T])
macro=unreal.load_asset(module.ROOT+'/Texture/T_FS_TerrainMacro');assert macro
macro.set_editor_property('srgb',True)
macro.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);macro.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
unreal.EditorAssetLibrary.save_loaded_asset(macro)
path=module.ROOT+'/Material/M_FS_Landscape'
mat=unreal.load_asset(path)
if not mat:mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_FS_Landscape',module.ROOT+'/Material',unreal.Material,unreal.MaterialFactoryNew())
M=unreal.MaterialEditingLibrary
M.delete_all_material_expressions(mat)
def node(cls,x,y,**props):
    n=M.create_material_expression(mat,cls,x,y)
    for k,v in props.items():n.set_editor_property(k,v)
    return n
def link(a,b,pin='',output=''):assert M.connect_material_expressions(a,output,b,pin)
world=node(unreal.MaterialExpressionWorldPosition,-900,0)
xy=node(unreal.MaterialExpressionComponentMask,-700,0,r=True,g=True,b=False,a=False);link(world,xy)
divide=node(unreal.MaterialExpressionDivide,-500,0,const_b=12600.0);link(xy,divide,'A')
offset=node(unreal.MaterialExpressionAdd,-300,0,const_b=.5);link(divide,offset,'A')
tex=node(unreal.MaterialExpressionTextureSample,-80,0,texture=macro,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR);link(offset,tex,'UVs')
M.connect_material_property(tex,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
rough=node(unreal.MaterialExpressionConstant,-100,240,r=.93);M.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
# 승인된 흙 표면의 미세 법선은 2m 반복, 매크로 색은 전체 지형 범위에 고정한다.
detail_uv=node(unreal.MaterialExpressionDivide,-500,400,const_b=200.0);link(xy,detail_uv,'A')
normal=unreal.load_asset('/Game/Assets/SobanggunEnvironment/FireStationBase/Texture/T_Sobanggun_FS_GroundProxy_Normal')
if normal:
    n=node(unreal.MaterialExpressionTextureSample,-250,400,texture=normal,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL);link(detail_uv,n,'UVs');M.connect_material_property(n,'RGB',unreal.MaterialProperty.MP_NORMAL)
M.recompile_material(mat);unreal.EditorAssetLibrary.set_metadata_tag(mat,'SobanggunImportOwner',manifest['owner']);unreal.EditorAssetLibrary.save_loaded_asset(mat)
(OUT/'PrepareReport.json').write_text(json.dumps({'pass':True,'meshes':meshes,'landscape_material':path},indent=2),encoding='utf-8')
unreal.log('FIRESTATION_TERRAIN_ASSETS_READY')
