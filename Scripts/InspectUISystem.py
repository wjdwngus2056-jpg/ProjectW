"""저장된 화면 계약과 행 교체를 메모리에서 확인한다. 게임플레이·에셋 저장은 하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
table = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
assert table
original = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)
rows = json.loads(original)
assert {row['Name'] for row in rows} == {'Mission.HUD', 'Mission.Result'}
audit = {'scope': 'saved asset contracts and in-memory DataTable row replacement; no gameplay simulation', 'rows': json.loads(original)}


def check(path, parent):
    cls = unreal.load_class(None, path)
    assert cls, path
    assert isinstance(unreal.get_default_object(cls), parent), path
    return cls.get_path_name()


audit['hud'] = check('/Game/UI/Mission/WBP_MissionHUD.WBP_MissionHUD_C', unreal.WMissionHUDWidget)
audit['compact'] = check('/Game/UI/Mission/WBP_MissionHUD_Compact.WBP_MissionHUD_Compact_C', unreal.WMissionHUDWidget)
audit['result'] = check('/Game/UI/Mission/WBP_MissionResult.WBP_MissionResult_C', unreal.WMissionResultWidget)
assert unreal.get_default_object(unreal.load_class(None, audit['compact'])).get_editor_property('compact_layout')
try:
    for row in rows:
        if row['Name'] == 'Mission.HUD':
            row['WidgetClass'] = audit['compact']
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
    replaced = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    assert 'WBP_MissionHUD_Compact' in next(row for row in replaced if row['Name'] == 'Mission.HUD')['WidgetClass']
    audit['row_swap_resolves_compact_contract'] = True
finally:
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, original)
audit['disk_assets_changed'] = False
(root / 'Saved/UISystemAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('UISystem saved contracts and in-memory row swap passed; runtime play is pending user verification.')
