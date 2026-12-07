"""수정된 CornerWall 한 종만 기존 에셋 경로에 재임포트한다."""
import importlib.util
import json
from pathlib import Path
import shutil
import unreal

project=Path(unreal.Paths.project_dir()).resolve()
spec=importlib.util.spec_from_file_location('sobanggun_props_import',project/'Scripts/ImportSobanggunProps.py')
helper=importlib.util.module_from_spec(spec)
spec.loader.exec_module(helper)
item=next(a for a in helper.MANIFEST['assets'] if a['id']=='CornerWall')
helper.MANIFEST={**helper.MANIFEST,'assets':[item]}
audit=project/'Saved/SobanggunCornerWallReimport'
audit.mkdir(parents=True,exist_ok=True)
backup=Path(item['fbx']).parents[3]/'before-unreal'
backup.mkdir(exist_ok=True)
paths=[helper.ROOT+'/Mesh/SM_Sobanggun_CornerWall',helper.ROOT+'/Material/MI_Sobanggun_CornerWall']
paths += [helper.ROOT+'/Texture/T_Sobanggun_CornerWall_'+role for role in item['textures']]
for path in paths:
    helper.ensure_owned(path)
    filename=project/'Content'/Path(path.removeprefix('/Game/')+'.uasset')
    if filename.is_file() and not (backup/filename.name).exists():
        shutil.copy2(filename,backup/filename.name)
variable='Interchange.FeatureFlags.Import.Enable'
old=unreal.SystemLibrary.get_console_variable_bool_value(variable)
unreal.SystemLibrary.execute_console_command(None,variable+' 0')
try:
    helper.import_textures()
    master=unreal.load_asset(helper.ROOT+'/Material/M_SobanggunProps')
    assert isinstance(master,unreal.Material)
    helper.import_meshes(helper.make_instances(master))
    report={'pass':True,'id':'CornerWall','paths':paths,'triangles':item['triangles'],'collision_hulls':item['collision_hulls'],
            'fbx':item['fbx'],'source_sha256':item['fbx_sha256'],'scope':'CornerWall 한 종만 재임포트. 같은 에셋 경로와 피벗 유지.'}
    (audit/'ImportReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.log('CORNERWALL_REIMPORT_COMPLETE '+json.dumps(report,ensure_ascii=False))
finally:
    unreal.SystemLibrary.execute_console_command(None,variable+(' 1' if old else ' 0'))
