"""에디터에서 행을 편집/저장한 뒤 추적 JSON만 갱신한다. 에셋이나 행은 수정하지 않는다."""
import json
import csv
import io
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()) / 'Content/Items/Data'
for name in ['DT_Items', 'DT_Runes_Common', 'DT_Runes_Rare', 'DT_Runes_Epic', 'DT_Runes_Legendary']:
    asset = unreal.load_asset('/Game/Items/Data/' + name)
    assert asset, name
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))
    (root / (name + '.json')).write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
# 태그 사전과 설명 문구도 같은 편집 원칙을 따른다. 미구성된 이전 checkout에서는 건너뛴다.
tag_table = unreal.load_asset('/Game/UI/Data/DT_GameplayTagDisplay') if unreal.EditorAssetLibrary.does_asset_exist('/Game/UI/Data/DT_GameplayTagDisplay') else None
if tag_table:
    source = root.parent.parent / 'UI/Data/DT_GameplayTagDisplay.json'
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(tag_table))
    source.write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
strings = unreal.load_asset('/Game/UI/Data/ST_Enhancement') if unreal.EditorAssetLibrary.does_asset_exist('/Game/UI/Data/ST_Enhancement') else None
if strings:
    source = root.parent.parent / 'UI/Data/ST_Enhancement.csv'
    rows = list(csv.DictReader(io.StringIO(unreal.WSkillTreeAssetBuilder.export_display_text(strings))))
    rows.sort(key=lambda row: row['Key'])
    with source.open('w', encoding='utf-8', newline='') as output:
        writer = csv.DictWriter(output, fieldnames=['Key', 'SourceString'], quoting=csv.QUOTE_ALL)
        writer.writeheader()
        writer.writerows({'Key': row['Key'], 'SourceString': row['SourceString']} for row in rows)
unreal.log('RuneDefinitions tracked item/tag JSON and UI text CSV sources synchronized.')
