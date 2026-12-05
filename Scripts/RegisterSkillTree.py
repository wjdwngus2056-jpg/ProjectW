"""인벤토리 PR #8의 공용 메뉴가 머지된 뒤 스킬트리 행과 검증 보상만 연결한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
bp = unreal.load_asset('/Game/UI/SkillTree/WBP_SkillTree')
assert bp
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert isinstance(unreal.get_default_object(bp.generated_class()), unreal.WMenuWidget)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)

screens = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
assert screens
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(screens))
assert any(row['Name'] == 'Items.Inventory' for row in rows), '인벤토리 공용 메뉴 머지가 먼저 필요합니다.'
if not any(row['Name'] == 'Progression.SkillTree' for row in rows):
    rows.append({'Name': 'Progression.SkillTree', 'Layer': 'Menu',
                 'WidgetClass': '/Game/UI/SkillTree/WBP_SkillTree.WBP_SkillTree_C', 'ZOrder': 0})
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(screens, json.dumps(rows))
    assert unreal.EditorAssetLibrary.save_loaded_asset(screens, only_if_is_dirty=False)

missions = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert missions
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(missions))
sample = next(row for row in rows if row['Name'] == 'Mission_Test')
amount = int(sample['SuccessCurrencyReward'])
assert amount in (0, 100), '이미 편집한 보상량을 자동으로 덮어쓰지 않습니다.'
if amount == 0:
    sample['SuccessCurrencyReward'] = 100
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(missions, json.dumps(rows))
    unreal.EditorAssetLibrary.set_metadata_tag(missions, 'SkillTreeRewardPurpose',
        'Mission_Test 성공 보상 100은 검증용 샘플. 최종 재화명·보상량·병법 배율은 미정.')
    assert unreal.EditorAssetLibrary.save_loaded_asset(missions, only_if_is_dirty=False)
unreal.log('Registered SkillTree with existing menu host; preserved other screen and mission rows.')
