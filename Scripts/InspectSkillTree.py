"""새 프로세스에서 저장 정의·공용 메뉴·적용 컴포넌트를 읽기 전용으로 확인한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())


def rows(path):
    asset = unreal.load_asset(path)
    assert asset, path
    return asset, json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(asset))


table, nodes = rows('/Game/AbilitySystem/Progression/DT_SkillTree')
errors = unreal.WSkillTreeLibrary.validate_table(table)
assert errors is not None and not errors, errors
assert len(nodes) == 6
assert {node['Branch'] for node in nodes} == {'Firefighting', 'Rescue', 'Melee', 'Strategy'}
assert all(node['NodeId'] == node['Name'] and node['bDevelopmentSample'] for node in nodes)
assert next(node for node in nodes if node['Name'] == 'Rescue.FirstAid.II')['Prerequisites'] == ['Rescue.FirstAid']
starter = next(node for node in nodes if node['Name'] == 'Fire.BasicBolt')
assert starter['bInitiallyLearned'] and starter['Cost'] == 0 and not starter['Prerequisites']
bolt_effect = unreal.load_asset('/Game/AbilitySystem/Progression/Effects/DA_LearnBasicBolt')
bolt_class = unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_Test_Bolt.AS_Test_Bolt_C')
assert bolt_effect.get_editor_property('ability_class') == bolt_class
_, registered = rows('/Game/UI/Data/DT_UIScreens')
assert {'Mission.HUD', 'Mission.Result', 'Items.Inventory', 'Progression.SkillTree'} <= {row['Name'] for row in registered}
menu = next(row for row in registered if row['Name'] == 'Progression.SkillTree')
assert menu['Layer'] == 'Menu'
widget = unreal.get_default_object(unreal.load_class(None, menu['WidgetClass']))
assert isinstance(widget, unreal.WSkillTreeWidget) and isinstance(widget, unreal.WMenuWidget)
_, missions = rows('/Game/Mission/Data/DT_MissionDefinition')
assert next(row for row in missions if row['Name'] == 'Mission_Test')['SuccessCurrencyReward'] == 100
player = unreal.get_default_object(unreal.load_class(None, '/Game/Actors/Character/BP_PlayerCharacter.BP_PlayerCharacter_C'))
assert player.get_component_by_class(unreal.WLearnedSkillsComponent)
assert player.get_component_by_class(unreal.WInventoryComponent)
assert player.get_component_by_class(unreal.WSkillComponent)
hud = unreal.get_default_object(unreal.WMissionLoopHUD)
assert hud.get_component_by_class(unreal.WMenuHost)
assert hud.get_component_by_class(unreal.WSkillTreeUIBridge)
assert hud.get_component_by_class(unreal.WInventoryUIBridge)
audit = {'scope': 'saved definitions and menu contracts; user gameplay pending', 'nodes': nodes,
         'menu': menu, 'sample_mission_reward': 100, 'shared_menu_preserved': True}
(root / 'Saved/SkillTreeAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SkillTree saved assets and shared menu contracts passed; user play remains pending.')
