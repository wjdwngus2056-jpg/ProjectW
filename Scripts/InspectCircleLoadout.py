"""저장된 정의와 등록 화면의 공통 부모 계약을 새 프로세스에서 읽기 전용으로 확인한다."""
import json
from pathlib import Path
import unreal


def rows(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))


circles = rows('/Game/Items/Data/DT_Circles')
hotbar = rows('/Game/AbilitySystem/Progression/DT_Hotbar')
nodes = rows('/Game/AbilitySystem/Progression/DT_SkillTree')
node_ids = {row['Name'] for row in nodes}
assert len(circles) == 2 and len(hotbar) == 4  # 검증용 구성 수만 확인한다.
assert len({row['SkillSlotId'] for row in circles}) == len(circles)
assert all(row['InitialNodeId'] in node_ids and row['SkillSlotId'] for row in circles)
assert all('클릭' not in row['DisplayName'] for row in circles)
assert len({row['Name'] for row in hotbar}) == len(hotbar)
registered = rows('/Game/UI/Data/DT_UIScreens')
for name, expected in (('Items.Inventory', unreal.WInventoryWidget), ('Progression.SkillTree', unreal.WSkillTreeWidget)):
    row = next(row for row in registered if row['Name'] == name)
    widget = unreal.get_default_object(unreal.load_class(None, row['WidgetClass']))
    assert isinstance(widget, expected) and isinstance(widget, unreal.WCircleMenuWidget)
    assert row['Layer'] == 'Menu'
player = unreal.get_default_object(unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C'))
assert player.get_component_by_class(unreal.WHotbarInputComponent)
assert player.get_component_by_class(unreal.WLearnedSkillsComponent)
errors = unreal.WSkillTreeLibrary.validate_table(unreal.load_asset('/Game/AbilitySystem/Progression/DT_SkillTree'))
assert errors is not None and not errors, errors
audit = {'scope': 'saved definitions/common UMG contracts; mouse/key user play pending', 'circles': circles,
         'hotbar': hotbar, 'shared_menu_registry_preserved': True, 'shared_parent': 'WCircleMenuWidget',
         'engine': unreal.SystemLibrary.get_engine_version()}
(Path(unreal.Paths.project_dir()) / 'Saved/CircleLoadoutAssetAudit.json').write_text(
    json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('CircleLoadout saved definitions/common screen contracts passed. User play remains pending.')
