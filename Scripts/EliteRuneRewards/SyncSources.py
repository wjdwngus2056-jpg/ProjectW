"""에디터에서 저장한 드랍 프로필을 추적 원본으로 내보낸다. 수동 편집 행을 덮어쓰지 않는다."""
import json
from pathlib import Path
import unreal

table = unreal.load_asset('/Game/Items/Data/DT_RuneDrops')
source = Path(unreal.Paths.project_dir()) / 'Content/Items/Data/DT_RuneDrops.json'
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
source.write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
table.get_editor_property('asset_import_data').scripted_add_filename(str(source), 0, '')
assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
