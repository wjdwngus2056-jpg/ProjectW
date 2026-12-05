"""새 프로세스에서 저장된 에셋·태그·연결을 검사한다. 플레이/에셋 저장은 하지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())


def rows(name):
    asset = unreal.load_asset('/Game/Items/Data/' + name)
    assert asset, name
    return json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))


items = rows('DT_Items')
slots = rows('DT_ItemSlots')
circles = rows('DT_Circles')
assert len(items) == 2 and len(slots) == 12 and len(circles) == 2
assert len([slot for slot in slots if slot['bStorage']]) == 6
assert len([slot for slot in slots if slot['bInitiallyLocked']]) == 1
screens = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
registered = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(screens))
assert {'Mission.HUD', 'Mission.Result', 'Items.Inventory'} <= {row['Name'] for row in registered}
menu = next(row for row in registered if row['Name'] == 'Items.Inventory')
assert menu['Layer'] == 'Menu'
cls = unreal.load_class(None, menu['WidgetClass'])
assert isinstance(unreal.get_default_object(cls), unreal.WInventoryWidget)
assert isinstance(unreal.get_default_object(cls), unreal.WMenuWidget)
bolt = unreal.get_default_object(unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C'))
assert str(bolt.get_editor_property('ability_id')) == 'Test_Bolt'
assert 'Skill.Element.Water' in bolt.get_editor_property('ability_tags').export_text()
assert 'Skill.Type.Projectile' in bolt.get_editor_property('ability_tags').export_text()
assert 'Skill.Feature.Suppression' in bolt.get_editor_property('supported_modifier_features').export_text()
area = unreal.get_default_object(unreal.load_class(None, '/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse.AS_PrototypeAreaPulse_C'))
area_id = str(area.get_editor_property('ability_id'))
assert area_id in next(row for row in circles if row['Name'] == 'Circle.2')['AbilityIds'], area_id
assert 'Skill.Feature.Suppression' not in area.get_editor_property('supported_modifier_features').export_text()
player = unreal.get_default_object(unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C'))
assert player.get_component_by_class(unreal.WInventoryComponent)
audit = {'scope': 'saved assets and contracts only; user gameplay pending', 'items': items, 'slots': slots,
         'circles': circles, 'menu': menu, 'bolt_tags': bolt.get_editor_property('ability_tags').export_text(),
         'bolt_features': bolt.get_editor_property('supported_modifier_features').export_text(), 'area_id': area_id}
(root / 'Saved/CircleInventoryAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('CircleInventory saved asset contracts passed; actual drag/drop gameplay remains user verification.')
