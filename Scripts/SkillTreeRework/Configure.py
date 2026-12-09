"""확정 트리의 표시·그래프만 갱신한다. 기존 안정 ID·효과·사용자 비용과 진행 저장은 보존한다."""
from pathlib import Path
import json
import unreal

ROOT = Path(unreal.Paths.project_dir())
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def required(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return asset


def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def ability(name, parent, **settings):
    path = '/Game/AbilitySystem/Progression/Abilities/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        bp = required(path)
        if unreal.EditorAssetLibrary.get_metadata_tag(bp, 'SkillTreeReworkConfigured') == '1':
            return bp.generated_class()
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = TOOLS.create_asset(name, path.rsplit('/', 1)[0], unreal.Blueprint, factory)
    assert bp
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.modify()
    for key, value in settings.items():
        cdo.set_editor_property(key, value)
    unreal.EditorAssetLibrary.set_metadata_tag(bp, 'SkillTreeReworkConfigured', '1')
    save(bp)
    return bp.generated_class()


def effect(name, cls, **settings):
    path = '/Game/AbilitySystem/Progression/Effects/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return required(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    asset = TOOLS.create_asset(name, path.rsplit('/', 1)[0], cls, factory)
    assert asset
    for key, value in settings.items():
        asset.set_editor_property(key, value)
    save(asset)
    return asset


# 기존 native 자기 회복·일격의 ID/기본값은 유지하며 수치를 편집할 BP 정의를 제공한다.
for name, parent, effect_name in [('AS_FirstAid', unreal.WAbility_FirstAid, 'DA_LearnFirstAid'),
                                   ('AS_Strike', unreal.WAbility_Melee, 'DA_LearnMelee')]:
    editable = ability(name, parent)
    unlock = required('/Game/AbilitySystem/Progression/Effects/' + effect_name)
    if unlock.get_editor_property('ability_class') == parent.static_class():
        unlock.modify()
        unlock.set_editor_property('ability_class', editable)
        save(unlock)

repel = ability('AS_Repel', unreal.WAbility_Melee, ability_id='MeleeRepel', knockback_speed=600.0,
                recovery_seconds=0.4, base_cooldown_seconds=2.0)
sweep = ability('AS_Sweep', unreal.WAbility_Melee, ability_id='MeleeSweep', hit_all=True,
                half_angle_degrees=85.0, reach=220.0, damage=20.0, base_cooldown_seconds=2.0)
aid = ability('AS_AllyAid', unreal.WAbility_AllySupport)
guard = ability('AS_AllyGuard', unreal.WAbility_AllyGuard)
scout = ability('AS_Scout', unreal.WAbility_Scout)
for name, cls in [('DA_LearnRepel', repel), ('DA_LearnSweep', sweep), ('DA_LearnAllyAid', aid),
                  ('DA_LearnAllyGuard', guard), ('DA_LearnScout', scout)]:
    effect(name, unreal.WLearnAbilityEffect, ability_class=cls)
for name, benefit, magnitude, limit in [
    ('DA_WaterFocus', unreal.WTrainingBenefit.WATER_FOCUS, 0.1, 0.5),
    ('DA_WetGround', unreal.WTrainingBenefit.WET_GROUND, 3.0, 0.0),
    ('DA_RescueSpeed', unreal.WTrainingBenefit.RESCUE_SPEED, 0.2, 5.0),
    ('DA_Footwork', unreal.WTrainingBenefit.MELEE_RECOVERY, 0.5, 0.0),
    ('DA_Combo', unreal.WTrainingBenefit.MELEE_COMBO, 0.25, 3.0),
]:
    effect(name, unreal.WTrainingBonusEffect, benefit=benefit, magnitude=magnitude, limit_or_seconds=limit)

table = required('/Game/AbilitySystem/Progression/DT_SkillTree')
existing = {r['Name']: r for r in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))}
source = json.loads((ROOT / 'Content/AbilitySystem/Progression/DT_SkillTree.json').read_text(encoding='utf-8-sig'))
for row in source:
    if row['Name'] in existing:
        # 이번 승인 항목만 덮어쓴다. 비용과 기존 효과 참조는 디자이너 편집값을 유지한다.
        target = existing[row['Name']]
        for key in ('DisplayName', 'Description', 'Prerequisites', 'Position', 'bImplemented', 'UnavailableReason'):
            target[key] = row[key]
    else:
        existing[row['Name']] = row
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(list(existing.values())))
errors = unreal.WSkillTreeLibrary.validate_table(table)
assert errors is not None and not errors, str(errors)
save(table)

# 새 진행은 수뢰탄으로 시작한다. 기존 저장의 낙수격 습득·써클·단축바는 변경하지 않는다.
circles = required('/Game/Items/Data/DT_Circles')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(circles))
for row in rows:
    row['LegacyInitialNodeId'] = 'Fire.WaterPulse' if row['Name'] == 'Circle.2' else 'None'
    if row['Name'] == 'Circle.2':
        row['InitialNodeId'] = 'None'
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(circles, json.dumps(rows))
save(circles)


def widget(name, parent, kind, child=None):
    path = '/Game/UI/SkillTree/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        bp = required(path)
    else:
        factory = unreal.WidgetBlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = TOOLS.create_asset(name, '/Game/UI/SkillTree', unreal.WidgetBlueprint, factory)
    assert bp
    if unreal.EditorAssetLibrary.get_metadata_tag(bp, 'SkillTreeDesignerVersion') != '1':
        assert unreal.WSkillTreeAssetBuilder.build_designer(bp, kind, child), path
        unreal.EditorAssetLibrary.set_metadata_tag(bp, 'SkillTreeDesignerVersion', '1')
        unreal.EditorAssetLibrary.set_metadata_tag(bp, 'PrototypePurpose', '테스트용 임시 UI: 확정 스킬 트리와 공용 써클 구매·장착 검토')
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
    return bp


card = widget('WBP_SkillTreeNode', unreal.WSkillTreeNodeCard, 'Card')
graph = widget('WBP_SkillTreeGraph', unreal.WSkillTreeGraphWidget, 'Graph')
cdo = unreal.get_default_object(graph.generated_class())
cdo.modify()
cdo.set_editor_property('node_card_class', card.generated_class())
save(graph)
tree = widget('WBP_SkillTree', unreal.WSkillTreeWidget, 'Tree', graph.generated_class())
for obj in (card, graph, tree):
    assert unreal.WSkillTreeAssetBuilder.repair_designer_references(obj, card.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(obj)
    save(obj)
unreal.log('SkillTreeRework: 20 nodes, blocked dependencies, saved Designer templates configured. User saves untouched.')
