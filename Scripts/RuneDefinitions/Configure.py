"""최초 등급 정의/아이템 Designer 구성. 기존 수동 편집 행은 덮어쓰지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()
purpose = '테스트용 임시 UI/강화석: 행 추가·지급·써클·실제 진압 검증. 정식 아트/밸런스 아님.'


def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def rows(asset):
    return json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))


def export(asset, filename):
    source = root / 'Content/Items/Data' / filename
    source.write_text(json.dumps(rows(asset), ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    asset.get_editor_property('asset_import_data').scripted_add_filename(str(source), 0, '')
    save(asset)


def icon(name):
    path = '/Game/Items/Icons/' + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        task = unreal.AssetImportTask()
        task.filename = str(root / 'Scripts/RuneDefinitions/Icons' / (name + '.png'))
        task.destination_path = '/Game/Items/Icons'
        task.destination_name = name
        task.automated = True
        task.save = True
        assets.import_asset_tasks([task])
    result = unreal.load_asset(path)
    assert result
    result.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    result.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    unreal.EditorAssetLibrary.set_metadata_tag(result, 'Purpose', purpose)
    save(result)
    return path + '.' + name


pressure_icon = icon('T_RunePressure')
jet_icon = icon('T_RuneJet')


def rune(identifier, name, description, tags, modifiers, texture):
    query = unreal.WRuneEditorLibrary.make_target_query(tags)
    return {'Name': identifier, 'DisplayName': name, 'Description': description, 'Icon': texture,
            'TargetQuery': query.export_text(), 'Modifiers': modifiers}


def modifier(stat, operation, value):
    return {'Stat': stat, 'Operation': operation, 'Value': value}


samples = {
    'Common': [rune('Rune.WaterPressure', '수압 강화석',
                    '같은 써클의 물 투사체: 한 발의 진압량 +25. 진압 가산 합계 ±100 상한(임시).',
                    ['Skill.Element.Water', 'Skill.Type.Projectile'],
                    [modifier('Suppression', 'Add', 25)], pressure_icon)],
    'Rare': [rune('Rune.WaterJet', '분사 강화석',
                  '같은 써클의 물 빔·지속 분사: 초당 진압량 +50%. 진행 중 실행에는 소급 적용하지 않음.',
                  ['Skill.Element.Water', 'Skill.Type.Beam', 'Skill.Cast.Channeling'],
                  [modifier('Suppression', 'Ratio', 0.5)], jet_icon)],
    'Epic': [rune('Rune.WaterPressureMastery', '숙련 수압 강화석',
                  '같은 써클의 물 투사체: 한 발의 진압량 +40, 쿨다운 -20%. 검증용 수치.',
                  ['Skill.Element.Water', 'Skill.Type.Projectile'],
                  [modifier('Suppression', 'Add', 40), modifier('CooldownSeconds', 'Ratio', -0.2)], pressure_icon)],
    'Legendary': [rune('Rune.FirstAidMastery', '구호 강화석',
                      '같은 써클의 회복 술법: 회복량 +50%, 쿨다운 -25%. 해당 스탯을 모두 지원하는 경우 적용.',
                      ['Skill.Type.Healing'],
                      [modifier('Healing', 'Ratio', 0.5), modifier('CooldownSeconds', 'Ratio', -0.25)], jet_icon)]
}

for tier, initial in samples.items():
    name = 'DT_Runes_' + tier
    path = '/Game/Items/Data/' + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        factory = unreal.DataTableFactory()
        factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WRuneDefinition'))
        table = assets.create_asset(name, '/Game/Items/Data', unreal.DataTable, factory)
        assert table
        assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(initial, ensure_ascii=False))
        unreal.EditorAssetLibrary.set_metadata_tag(table, 'Purpose', purpose)
        save(table)
    else:
        table = unreal.load_asset(path)
    export(table, name + '.json')

# 안정 ID는 그대로 두고 일반 테이블의 구형 행만 한 번 이행한다.
items = unreal.load_asset('/Game/Items/Data/DT_Items')
item_rows = rows(items)
legacy = [r for r in item_rows if r['Name'] == 'Rune.WaterPressure']
if legacy:
    assert len(legacy) == 1 and legacy[0]['SuppressionBonus'] == 25, '수동 변경된 구형 행은 확인 후 이행해야 합니다.'
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(
        items, json.dumps([r for r in item_rows if r['Name'] != 'Rune.WaterPressure'], ensure_ascii=False))
    save(items)
export(items, 'DT_Items.json')

slot_path = '/Game/UI/Inventory/WBP_ItemSlot'
if not unreal.EditorAssetLibrary.does_asset_exist(slot_path):
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class', unreal.WItemSlotWidget)
    widget = assets.create_asset('WBP_ItemSlot', '/Game/UI/Inventory', unreal.WidgetBlueprint, factory)
    assert unreal.WSkillTreeAssetBuilder.build_designer(widget, 'ItemSlot', None)
    unreal.BlueprintEditorLibrary.compile_blueprint(widget)
    unreal.EditorAssetLibrary.set_metadata_tag(widget, 'Purpose', purpose)
    save(widget)
slot_class = unreal.load_class(None, slot_path + '.WBP_ItemSlot_C')
assert slot_class
for path in ['/Game/UI/Inventory/WBP_Inventory', '/Game/UI/SkillTree/WBP_SkillTree']:
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(unreal.load_class(None, path + '.' + path.rsplit('/', 1)[1] + '_C'))
    cdo.set_editor_property('item_slot_class', slot_class)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)

assert not unreal.WRuneEditorLibrary.validate_catalog(), unreal.WRuneEditorLibrary.validate_catalog()
unreal.log('RuneDefinitions configured: four stored tiers, legacy ID migrated, shared Designer item template.')
