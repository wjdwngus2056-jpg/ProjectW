"""미션 강화석의 작은 테스트 정의와 등록 UMG만 만든다. 기존 행/에셋은 보존한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()
purpose = '테스트용 임시 UI/정의: 강화석 드래그 장착·해제·미션 정리. 최종 소켓/해금/밸런스 아님.'


def table(name, struct_name, rows):
    path = '/Game/Items/Data/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.' + struct_name))
    result = assets.create_asset(name, '/Game/Items/Data', unreal.DataTable, factory)
    assert result
    # UE 5.8 DataTableJSON은 태그 구조체에 배열 대신 구조체 문자열을 요구한다.
    defaults = {
        'WItemDefinition': {'DisplayName': '', 'Description': '', 'Color': {'R': 1, 'G': 1, 'B': 1, 'A': 1},
                            'Lifetime': 'Mission', 'ItemTags': [], 'CompatibleSlotTypes': [],
                            'RequiredAbilityTags': [], 'RequiredFeature': '', 'SuppressionBonus': 0},
        'WItemSlotDefinition': {'DisplayName': '', 'bStorage': False, 'SlotType': '', 'RequiredItemTags': [],
                                'CircleId': 'None', 'bInitiallyLocked': False, 'DisplayOrder': 0},
        'WCircleDefinition': {'DisplayName': '', 'AbilityIds': [], 'bInitiallyUnlocked': False, 'DisplayOrder': 0}
    }[struct_name]
    rows = [dict(defaults, **row) for row in rows]
    for row in rows:
        for key in ['ItemTags', 'CompatibleSlotTypes', 'RequiredAbilityTags', 'RequiredItemTags']:
            if key in row:
                row[key] = '(GameplayTags=(' + ','.join('(TagName="' + tag + '")' for tag in row[key]) + '))'
        for key in ['RequiredFeature', 'SlotType']:
            if key in row:
                row[key] = '(TagName="' + row[key] + '")'
    source = root / 'Content/Items/Data' / (name + '.json')
    source.parent.mkdir(parents=True, exist_ok=True)
    source.write_text(json.dumps(rows, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(result, json.dumps(rows))
    unreal.EditorAssetLibrary.set_metadata_tag(result, 'Purpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(result, only_if_is_dirty=False)
    return result


table('DT_Items', 'WItemDefinition', [
    {'Name': 'Rune.WaterPressure', 'DisplayName': '수압 강화석',
     'Description': '개발용 미션 샘플. 같은 써클의 물 투사체 중 진압 기능을 지원하는 술법: 진압량 +25. 동일 효과 가산, 합계 +100 상한(임시). 진행 중 실행에는 소급 적용하지 않음.',
     'Color': {'R': 0.2, 'G': 0.8, 'B': 1.0, 'A': 1.0}, 'Lifetime': 'Mission',
     'ItemTags': ['Item.Type.Rune'], 'CompatibleSlotTypes': ['Slot.Type.Rune'],
     'RequiredAbilityTags': ['Skill.Type.Projectile', 'Skill.Element.Water'],
     'RequiredFeature': 'Skill.Feature.Suppression', 'SuppressionBonus': 25},
    # 다른 종류·수명이 UI 분기 없이 같은 요청 경로를 쓸 수 있는 정의. 실제 무기 지급/실행은 후속 범위.
    {'Name': 'Development.WeaponContract', 'DisplayName': '장비 계약 예시',
     'Description': '미지급 개발 정의. Owner 수명·무기 슬롯 호환성의 확장 계약이며 저장 기능이 아니다.',
     'Lifetime': 'Owner', 'ItemTags': ['Item.Type.Weapon'], 'CompatibleSlotTypes': ['Slot.Type.Weapon']}
])

slots = [{'Name': f'Bag.{i + 1:02}', 'DisplayName': f'보관 {i + 1}', 'bStorage': True, 'DisplayOrder': i} for i in range(6)]
for circle, count in [(1, 2), (2, 3)]:
    for index in range(count):
        slots.append({'Name': f'Circle.{circle}.Socket.{index + 1}', 'DisplayName': f'{circle}써클 · {index + 1}',
                      'SlotType': 'Slot.Type.Rune', 'RequiredItemTags': ['Item.Type.Rune'],
                      'CircleId': f'Circle.{circle}', 'bInitiallyLocked': circle == 2 and index == 2,
                      'DisplayOrder': circle * 10 + index})
slots.append({'Name': 'Equipment.Weapon', 'DisplayName': '무기 슬롯', 'SlotType': 'Slot.Type.Weapon',
              'RequiredItemTags': ['Item.Type.Weapon'], 'DisplayOrder': 40})
table('DT_ItemSlots', 'WItemSlotDefinition', slots)
table('DT_Circles', 'WCircleDefinition', [
    {'Name': 'Circle.1', 'DisplayName': '1써클 · 물 볼트 [좌클릭]', 'AbilityIds': ['Test_Bolt'],
     'bInitiallyUnlocked': True, 'DisplayOrder': 1},
    {'Name': 'Circle.2', 'DisplayName': '2써클 · 범위 술법 [우클릭]', 'AbilityIds': ['PrototypeAreaPulse'],
     'bInitiallyUnlocked': True, 'DisplayOrder': 2}
])

widget_path = '/Game/UI/Inventory/WBP_Inventory'
if not unreal.EditorAssetLibrary.does_asset_exist(widget_path):
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class', unreal.WInventoryWidget)
    widget = assets.create_asset('WBP_Inventory', '/Game/UI/Inventory', unreal.WidgetBlueprint, factory)
    assert widget
    unreal.BlueprintEditorLibrary.compile_blueprint(widget)
    unreal.EditorAssetLibrary.set_metadata_tag(widget, 'Purpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(widget, only_if_is_dirty=False)

screens = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
assert screens
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(screens))
if not any(row['Name'] == 'Items.Inventory' for row in rows):
    rows.append({'Name': 'Items.Inventory', 'Layer': 'Menu',
                 'WidgetClass': '/Game/UI/Inventory/WBP_Inventory.WBP_Inventory_C', 'ZOrder': 0})
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(screens, json.dumps(rows))
    assert unreal.EditorAssetLibrary.save_loaded_asset(screens, only_if_is_dirty=False)
unreal.log('CircleInventory first definitions and registered UMG configured; existing rows preserved.')
