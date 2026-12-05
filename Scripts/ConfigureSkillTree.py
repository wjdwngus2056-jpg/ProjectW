"""스킬트리 소유 에셋만 최초 생성한다. 공용 메뉴 등록·미션 테이블은 여기서 수정하지 않는다."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()
purpose = '검증용 샘플. 재화명·비용·회복·병법 배율은 최종 밸런스가 아님. 테스트용 임시 UI는 정식 디자인으로 교체.'


def effect(name, cls, **values):
    path = '/Game/AbilitySystem/Progression/Effects/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    asset = assets.create_asset(name, path.rsplit('/', 1)[0], cls, factory)
    assert asset
    for key, value in values.items():
        asset.set_editor_property(key, value)
    unreal.EditorAssetLibrary.set_metadata_tag(asset, 'PrototypePurpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    return asset


water = unreal.load_asset('/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse')
assert water
effect('DA_LearnWaterPulse', unreal.WLearnAbilityEffect, ability_class=water.generated_class())
bolt = unreal.load_asset('/Game/AbilitySystem/Bolts/AS_Test_Bolt')
assert bolt
effect('DA_LearnBasicBolt', unreal.WLearnAbilityEffect, ability_class=bolt.generated_class())
effect('DA_LearnFirstAid', unreal.WLearnAbilityEffect, ability_class=unreal.WAbility_FirstAid)
effect('DA_LearnMelee', unreal.WLearnAbilityEffect, ability_class=unreal.WAbility_Melee)
effect('DA_FirstAidBonus', unreal.WFirstAidBonusEffect, healing_bonus=15.0)
effect('DA_CurrencyBonus', unreal.WMissionCurrencyBonusEffect, bonus_basis_points=1000)

table_path = '/Game/AbilitySystem/Progression/DT_SkillTree'
if unreal.EditorAssetLibrary.does_asset_exist(table_path):
    table = unreal.load_asset(table_path)
    # 후속 추가 노드만 보강하고 기존 비용·효과·위치와 사용자 편집은 그대로 유지한다.
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    if not any(row['Name'] == 'Fire.BasicBolt' for row in rows):
        source_rows = json.loads((root / 'Content/AbilitySystem/Progression/DT_SkillTree.json').read_text(encoding='utf-8-sig'))
        rows.append(next(row for row in source_rows if row['Name'] == 'Fire.BasicBolt'))
        assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
        assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WSkillTreeNode'))
    table = assets.create_asset('DT_SkillTree', table_path.rsplit('/', 1)[0], unreal.DataTable, factory)
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(
        table, str(root / 'Content/AbilitySystem/Progression/DT_SkillTree.json'))
    unreal.EditorAssetLibrary.set_metadata_tag(table, 'PrototypePurpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)

errors = unreal.WSkillTreeLibrary.validate_table(table)
assert errors is not None and not errors, '\n'.join(errors or ['전체 그래프 검증 실패'])

widget_path = '/Game/UI/SkillTree/WBP_SkillTree'
if not unreal.EditorAssetLibrary.does_asset_exist(widget_path):
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class', unreal.WSkillTreeWidget)
    bp = assets.create_asset('WBP_SkillTree', '/Game/UI/SkillTree', unreal.WidgetBlueprint, factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    unreal.EditorAssetLibrary.set_metadata_tag(bp, 'PrototypePurpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
unreal.log('SkillTree definitions validated; shared screen registry and mission definitions preserved.')
