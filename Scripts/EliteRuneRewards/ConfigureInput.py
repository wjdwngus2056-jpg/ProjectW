"""술법 기본 키 5개와 공통 F 상호작용을 저장한다. 다른 액션의 수정자/트리거는 보존한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
context = unreal.load_asset('/Game/Input/IMC_MainIMC')
interaction = unreal.load_asset('/Game/Input/InputAction/IA_W_Interaction')
data = context.get_editor_property('default_key_mappings')
mappings = list(data.get_editor_property('mappings'))
others = [mapping.export_text() for mapping in mappings if mapping.get_editor_property('action') != interaction]
count = 0
for mapping in mappings:
    if mapping.get_editor_property('action') == interaction:
        key = unreal.Key()
        key.set_editor_property('key_name', 'F')
        assert str(key.get_editor_property('key_name')) == 'F'
        mapping.set_editor_property('key', key)
        count += 1
assert count == 1
context.modify()
data.set_editor_property('mappings', mappings)
context.set_editor_property('default_key_mappings', data)
assert others == [mapping.export_text() for mapping in context.get_editor_property('default_key_mappings').get_editor_property('mappings')
                  if mapping.get_editor_property('action') != interaction]
assert unreal.EditorAssetLibrary.save_loaded_asset(context, only_if_is_dirty=False)

table = unreal.load_asset('/Game/AbilitySystem/Progression/DT_Hotbar')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
for index, key in enumerate(['LeftMouseButton', 'RightMouseButton', 'Q', 'E', 'R']):
    identifier = 'Hotbar.' + str(index + 1)
    row = next((row for row in rows if row['Name'] == identifier), None)
    if row is None:
        row = {'Name': identifier, 'DisplayName': '술법 ' + str(index + 1)}
        rows.append(row)
    row['DefaultKey'] = {'KeyName': key}
    row['DisplayOrder'] = index
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows, ensure_ascii=False))
source = root / 'Content/AbilitySystem/Progression/DT_Hotbar.json'
saved = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
source.write_text(json.dumps(saved, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
table.get_editor_property('asset_import_data').scripted_add_filename(str(source), 0, '')
assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
unreal.log('ELITE_INPUT_CONFIGURED: F interaction; LMB/RMB/Q/E/R hotbar; unrelated main mappings unchanged.')
