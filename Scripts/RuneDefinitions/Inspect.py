"""별도 에디터 프로세스에서 저장본/추적 JSON과 Designer 계약만 읽기 검증한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
audit = {'tables': {}, 'designer': [], 'scope': 'stored assets; focused runtime test and user play are separate'}
ids = set()
for name in ['DT_Items', 'DT_Runes_Common', 'DT_Runes_Rare', 'DT_Runes_Epic', 'DT_Runes_Legendary']:
    asset = unreal.load_asset('/Game/Items/Data/' + name)
    assert asset, name
    saved = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))
    source = json.loads((root / 'Content/Items/Data' / (name + '.json')).read_text(encoding='utf-8'))
    assert saved == source, name + ': 저장본과 JSON 불일치'
    # 원본을 임시 테이블에 다시 읽어 쿼리 바이트열·스탯·Soft 참조의 왕복도 확인한다.
    probe = unreal.new_object(unreal.DataTable)
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(
        probe, json.dumps(source, ensure_ascii=False), asset.get_editor_property('row_struct'))
    assert json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(probe)) == source, name + ': 원본 재임포트 불일치'
    assert Path(asset.get_editor_property('asset_import_data').get_first_filename()).name == name + '.json'
    audit['tables'][name] = saved
    for row in saved:
        assert row['Name'] not in ids, row['Name']
        ids.add(row['Name'])
        if name != 'DT_Items':
            assert asset.get_editor_property('row_struct').get_name() == 'WRuneDefinition'
            assert unreal.load_asset(row['Icon']), row['Name']
assert 'Rune.WaterPressure' in ids and 'Rune.WaterJet' in ids and 'Development.WeaponContract' in ids
assert not unreal.WRuneEditorLibrary.validate_catalog(), unreal.WRuneEditorLibrary.validate_catalog()

slot = unreal.load_asset('/Game/UI/Inventory/WBP_ItemSlot')
descriptions = list(unreal.WSkillTreeAssetBuilder.describe_designer(slot))
for name in ['Frame|Border', 'Label|TextBlock', 'ItemName|TextBlock', 'RarityLabel|TextBlock', 'ItemIcon|Image', 'EmptyLabel|TextBlock', 'LockedLabel|TextBlock']:
    assert any(d.startswith(name) for d in descriptions), name
audit['designer'] = descriptions
for path in ['/Game/UI/Inventory/WBP_Inventory', '/Game/UI/SkillTree/WBP_SkillTree']:
    cls = unreal.load_class(None, path + '.' + path.rsplit('/', 1)[1] + '_C')
    cdo = unreal.get_default_object(cls)
    assert cdo.get_editor_property('item_slot_class').get_path_name() == '/Game/UI/Inventory/WBP_ItemSlot.WBP_ItemSlot_C'
player = unreal.get_default_object(unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C'))
assert player.get_component_by_class(unreal.WInventoryComponent)
(root / 'Saved/RuneDefinitionsAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('RuneDefinitions saved asset/source/Designer audit PASSED.')
