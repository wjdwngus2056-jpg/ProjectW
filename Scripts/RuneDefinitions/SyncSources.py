"""에디터에서 행을 편집/저장한 뒤 추적 JSON만 갱신한다. 에셋이나 행은 수정하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()) / 'Content/Items/Data'
for name in ['DT_Items', 'DT_Runes_Common', 'DT_Runes_Rare', 'DT_Runes_Epic', 'DT_Runes_Legendary']:
    asset = unreal.load_asset('/Game/Items/Data/' + name)
    assert asset, name
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))
    (root / (name + '.json')).write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('RuneDefinitions tracked JSON sources synchronized from saved/editor tables.')
