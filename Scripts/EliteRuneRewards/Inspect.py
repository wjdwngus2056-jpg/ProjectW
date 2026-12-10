"""별도 프로세스에서 저장된 프로필·Designer·단일 엘리트 연결을 재로드한다. 플레이 성공과 구분한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
audit = {'engine': unreal.SystemLibrary.get_engine_version(), 'drop_profiles': [], 'designer': {}, 'elite': []}
table = unreal.load_asset('/Game/Items/Data/DT_RuneDrops')
saved = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
source = json.loads((root / 'Content/Items/Data/DT_RuneDrops.json').read_text(encoding='utf-8'))
assert saved == source
probe = unreal.new_object(unreal.DataTable)
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(probe, json.dumps(source), table.get_editor_property('row_struct'))
assert json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(probe)) == source
assert not unreal.WRuneEditorLibrary.validate_catalog()
runes = {}
for tier in ['Common', 'Rare', 'Epic', 'Legendary']:
    definitions = unreal.load_asset('/Game/Items/Data/DT_Runes_' + tier)
    for row in json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(definitions)):
        assert row['Name'] not in runes
        runes[row['Name']] = tier
for profile in saved:
    assert 3 <= profile['CandidateCount'] <= 5
    assert all(entry['RuneId'] in runes for entry in profile['Entries'])
    assert unreal.load_class(None, profile['PickupClass'])
    audit['drop_profiles'].append(profile)

contracts = {
    'WBP_RuneReward': ['CandidateList', 'CloseButton', 'InventoryFullMessage', 'EquipHelp', 'ChoiceHelp'],
    'WBP_RuneRewardCard': ['ChooseButton', 'RuneIcon', 'RuneName', 'RarityText', 'DescriptionText', 'ConditionsText', 'EffectsText', 'CompatibleSkillsText']}
for name, bindings in contracts.items():
    bp = unreal.load_asset('/Game/UI/Rewards/' + name)
    assert bp and bp.generated_class()
    for binding in bindings:
        assert unreal.EditorUtilityLibrary.find_source_widget_by_name(bp, binding), binding
    button_label = 'ChooseButtonLabel' if name == 'WBP_RuneRewardCard' else 'CloseButtonLabel'
    assert not unreal.EditorUtilityLibrary.find_source_widget_by_name(bp, button_label).get_editor_property('auto_wrap_text')
    audit['designer'][name] = list(unreal.WSkillTreeAssetBuilder.describe_designer(bp))
screen = unreal.load_asset('/Game/UI/Rewards/WBP_RuneReward')
assert unreal.get_default_object(screen.generated_class()).get_editor_property('card_class').get_path_name() == '/Game/UI/Rewards/WBP_RuneRewardCard.WBP_RuneRewardCard_C'
registry = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(registry))
assert any(row['Name'] == 'Items.RuneReward' and row['Layer'] == 'Menu' and 'WBP_RuneReward_C' in row['WidgetClass'] for row in rows)
missions = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(missions))
mission = next(row for row in rows if row['Name'] == 'Mission_FirstCourtyard')
assert not mission['bGrantDevelopmentItems']
assert mission['RequiredObjectiveIds'] == ['First_RescueCitizen', 'First_Threat01', 'First_Threat02', 'First_Threat03']
assert mission['ExtractionPointId'] == 'First_EntryExit'

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if not isinstance(actor, unreal.WCombatTarget):
        continue
    reward = actor.get_component_by_class(unreal.WEliteRuneRewardComponent)
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    assert reward
    if reward.get_editor_property('elite'):
        assert str(objective.get_editor_property('objective_id')) == 'First_Threat01'
        profile = reward.get_editor_property('reward_profile')
        assert profile.get_editor_property('data_table') == table
        assert str(profile.get_editor_property('row_name')) == 'Elite.Validation'
        audit['elite'].append(actor.get_actor_label())
assert len(audit['elite']) == 1
audit['scope'] = 'saved assets/source round-trip and bindings; actual one-mission flow is recorded separately'
(root / 'Docs/EliteRuneRewards').mkdir(parents=True, exist_ok=True)
(root / 'Docs/EliteRuneRewards/AssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('ELITE_RUNE_REWARDS_ASSET_AUDIT_PASSED')
