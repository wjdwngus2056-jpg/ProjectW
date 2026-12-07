"""새 석재 키트만 Assets 하위 전용 폴더에 임포트한다. 기존 마스터는 읽기 전용."""
import unreal,json,importlib.util
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
def import_kit():
    manifest=json.loads((P/'Scripts/SobanggunStoneworkManifest.json').read_text(encoding='utf-8'))
    spec=importlib.util.spec_from_file_location('stonework_import_helper',str(P/'Scripts/ImportSobanggunProps.py'))
    helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
    helper.MANIFEST=manifest;helper.ROOT=manifest['destination'];helper.OWNER=manifest['owner'];helper.AUDIT=OUT
    for folder in ('Mesh','Material','Texture'):unreal.EditorAssetLibrary.make_directory(helper.ROOT+'/'+folder)
    variable='Interchange.FeatureFlags.Import.Enable';old=unreal.SystemLibrary.get_console_variable_bool_value(variable)
    unreal.SystemLibrary.execute_console_command(None,variable+' 0')
    try:
        helper.import_textures();meshes=helper.import_meshes(helper.make_instances(unreal.load_asset(manifest['master_material'])))
    finally:unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))
    soil={}
    for role,filename in [('Macro','T_Stonework_TerrainMacro.png'),('Normal','T_Stonework_SoilNormal_DX.png'),('Roughness','T_Stonework_SoilRoughness.png')]:
        name=Path(filename).stem;task=unreal.AssetImportTask()
        for k,v in {'filename':str(OUT/'soil'/filename),'destination_path':helper.ROOT+'/Texture','destination_name':name,'automated':True,'replace_existing':True,'save':False}.items():task.set_editor_property(k,v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task]);texture=unreal.load_asset(helper.ROOT+'/Texture/'+name);assert texture
        texture.set_editor_property('srgb',role=='Macro')
        if role=='Normal':texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif role=='Roughness':texture.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        if role=='Macro':
            texture.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP);texture.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
        unreal.EditorAssetLibrary.set_metadata_tag(texture,'SobanggunImportOwner',manifest['owner']);unreal.EditorAssetLibrary.save_loaded_asset(texture);soil[role]=texture.get_path_name()
    (OUT/'ImportReport.json').write_text(json.dumps({'pass':True,'meshes':meshes,'soil_textures':soil,'existing_building_assets_reimported':False},indent=2),encoding='utf-8')
    unreal.log('STONEWORK_KIT_IMPORTED '+str(len(meshes)))
    return soil
if __name__=='__main__':import_kit()
