"""공통 메뉴 등록은 유지하고 서클·단축바 정의와 기존 UMG 부모 계약만 갱신한다."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()

circle = unreal.load_asset('/Game/Items/Data/DT_Circles')
assert circle
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(circle))
updates = json.loads((root / 'Content/Items/Data/DT_Circles.json').read_text(encoding='utf-8'))
for update in updates:
    row = next(row for row in rows if row['Name'] == update['Name'])
    for key in ('DisplayName', 'SkillSlotId', 'InitialNodeId'):
        row[key] = update[key]
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(circle, json.dumps(rows))
assert unreal.EditorAssetLibrary.save_loaded_asset(circle, only_if_is_dirty=False)

path = '/Game/AbilitySystem/Progression/DT_Hotbar'
table = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not table:
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WHotbarDefinition'))
    table = assets.create_asset('DT_Hotbar', path.rsplit('/', 1)[0], unreal.DataTable, factory)
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(root / 'Content/AbilitySystem/Progression/DT_Hotbar.json'))
    unreal.EditorAssetLibrary.set_metadata_tag(table, 'PrototypePurpose', '검증용 단축바 4칸. 서클과 독립적이며 최종 슬롯 수/키 구성 미정.')
    assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)

for path in ('/Game/UI/SkillTree/WBP_SkillTree', '/Game/UI/Inventory/WBP_Inventory'):
    bp = unreal.load_asset(path)
    assert bp, path
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)

unreal.log('Circle and hotbar definitions configured. Shared screen registry preserved.')
