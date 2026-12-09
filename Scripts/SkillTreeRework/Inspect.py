"""별도 프로세스에서 저장된 트리·선행·지원 효과·Designer·등록 메뉴를 읽기 전용 검증한다."""
from pathlib import Path
import json
import unreal

ROOT = Path(unreal.Paths.project_dir())


def required(path):
    obj = unreal.load_asset(path)
    assert obj, path
    return obj


def rows(path):
    return json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(required(path)))


nodes = rows('/Game/AbilitySystem/Progression/DT_SkillTree')
source = json.loads((ROOT / 'Content/AbilitySystem/Progression/DT_SkillTree.json').read_text(encoding='utf-8-sig'))
assert len(nodes) == len(source) == 20
# UE가 저장한 FText는 현지화 키를 포함하므로 원문만 비교한다.
for node in nodes:
    for key in ('DisplayName', 'Description', 'UnavailableReason'):
        value = node[key]
        if value.startswith(('NSLOCTEXT(', 'LOCTEXT(', 'INVTEXT(')):
            node[key] = json.loads('[' + value[value.index('(') + 1:-1] + ']')[-1]
by_id = {n['Name']: n for n in nodes}
for expected in source:
    saved = by_id[expected['Name']]
    for key in ('NodeId', 'Branch', 'DisplayName', 'Description', 'Prerequisites', 'Position', 'Cost', 'bInitiallyLearned', 'bImplemented', 'UnavailableReason'):
        assert saved[key] == expected[key], (saved['Name'], key, saved[key], expected[key])
    if saved['bImplemented']:
        assert required(saved['Effect']), saved
    else:
        assert saved['Effect'] in ('None', '') and saved['UnavailableReason']
assert {n['Branch'] for n in nodes} == {'Firefighting', 'Rescue', 'Melee', 'Strategy'}
assert len([n for n in nodes if n['bImplemented']]) == 17
errors = unreal.WSkillTreeLibrary.validate_table(required('/Game/AbilitySystem/Progression/DT_SkillTree'))
assert errors is not None and not errors, str(errors)
original_ids = ['Fire.BasicBolt', 'Fire.WaterBlast', 'Fire.WaterPulse', 'Rescue.FirstAid', 'Melee.Strike']
expected_abilities = ['Test_Bolt', 'WaterBlast', 'PrototypeAreaPulse', 'PrototypeFirstAid', 'PrototypeMelee']
for id, expected_id in zip(original_ids, expected_abilities):
    effect = required(by_id[id]['Effect'])
    cdo = unreal.get_default_object(effect.get_editor_property('ability_class'))
    assert str(cdo.get_ability_id()) == expected_id

tree = required('/Game/UI/SkillTree/WBP_SkillTree')
designer = list(unreal.WSkillTreeAssetBuilder.describe_designer(tree))
assert {entry.split('|')[2] for entry in designer if len(entry.split('|')) > 2} >= {'멸화', '구명', '무예', '병법'}
assert {entry.split('|')[0] for entry in designer} >= {
    'Layout', 'CirclePanel', 'BarPanel', 'RightPanel', 'Highlight', 'Header',
    'CurrencyText', 'StatusText', 'DetailText', 'SkillGraph', 'PurchaseButton', 'CloseButton',
}
graph = required('/Game/UI/SkillTree/WBP_SkillTreeGraph')
card = required('/Game/UI/SkillTree/WBP_SkillTreeNode')
assert unreal.get_default_object(graph.generated_class()).get_editor_property('node_card_class') == card.generated_class()
assert any(entry.startswith('NodesCanvas|') for entry in unreal.WSkillTreeAssetBuilder.describe_designer(graph))
assert any(entry.startswith('NodeLabel|') for entry in unreal.WSkillTreeAssetBuilder.describe_designer(card))
# 클래스 기본값만으로 중첩 인스턴스의 누락과 저장 불가능한 메모리 폰트를 놓치지 않는다.
for asset in (tree, graph, card):
    entries = list(unreal.WSkillTreeAssetBuilder.describe_designer(asset))
    for entry in entries:
        if '|TextBlock|' in entry:
            assert '|Font=/Engine/EngineFonts/Roboto.Roboto' in entry, entry
embedded_templates = [entry for entry in designer if entry.startswith('GraphTemplate|')]
assert len(embedded_templates) == 1 and 'WBP_SkillTreeNode_C' in embedded_templates[0]
runtime_errors = unreal.WSkillTreeAssetBuilder.validate_runtime_display(
    tree, required('/Game/AbilitySystem/Progression/DT_SkillTree'))
assert runtime_errors is not None and not runtime_errors, str(runtime_errors)
screens = rows('/Game/UI/Data/DT_UIScreens')
assert {'Mission.HUD', 'Mission.Result', 'Items.Inventory', 'Progression.SkillTree'} <= {r['Name'] for r in screens}
circles = rows('/Game/Items/Data/DT_Circles')
assert next(r for r in circles if r['Name'] == 'Circle.1')['InitialNodeId'] == 'Fire.BasicBolt'
assert next(r for r in circles if r['Name'] == 'Circle.2')['InitialNodeId'] in ('None', '')
assert next(r for r in circles if r['Name'] == 'Circle.2')['LegacyInitialNodeId'] == 'Fire.WaterPulse'
assert len(rows('/Game/AbilitySystem/Progression/DT_Hotbar')) == 4

report = {'engine': unreal.SystemLibrary.get_engine_version(), 'nodes': nodes, 'designer': designer,
          'implemented': 17, 'blocked': ['Strategy.LootSelection', 'Strategy.Insight', 'Strategy.Lessons'],
          'stable_ability_ids': dict(zip(original_ids, expected_abilities)), 'shared_menu_preserved': True,
          'persistent_fonts': True, 'runtime_branches': 4, 'cards_per_branch': 5,
          'scope': 'saved assets and definition contracts; mouse/key gameplay awaits user review'}
(ROOT / 'Docs/SkillTreeRework/SavedAssetAudit.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SkillTreeRework saved-asset audit passed: 4 branches / 20 nodes / 17 implemented / 3 dependency locks / stable IDs / Designer bindings.')
