"""수정한 입력 에셋을 새 프로세스에서 읽고 계획한 키·참조·원본을 확인한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
context = unreal.load_asset('/Game/Input/IMC_MainIMC')
interaction = unreal.load_asset('/Game/Input/InputAction/IA_W_Interaction')
mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
bindings = [{'action': mapping.get_editor_property('action').get_name(), 'key': str(mapping.get_editor_property('key').get_editor_property('key_name'))}
            for mapping in mappings]
interact_keys = [row['key'] for row in bindings if row['action'] == interaction.get_name()]
assert interact_keys == ['F'], interact_keys
assert all(row['action'] in ['IA_W_BasicAttack', 'IA_W_SpecialAttack'] or row['key'] not in ['Q', 'E', 'R'] for row in bindings)
table = unreal.load_asset('/Game/AbilitySystem/Progression/DT_Hotbar')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
assert rows == json.loads((root / 'Content/AbilitySystem/Progression/DT_Hotbar.json').read_text(encoding='utf-8'))
rows.sort(key=lambda row: row['DisplayOrder'])
assert [row['Name'] for row in rows] == ['Hotbar.' + str(index) for index in range(1, 6)]
assert [row['DefaultKey']['KeyName'] for row in rows] == ['LeftMouseButton', 'RightMouseButton', 'Q', 'E', 'R']
controller_bp = unreal.load_asset('/Game/Core/Framework/PlayerController/BP_WPlayerController')
controller = unreal.get_default_object(controller_bp.generated_class())
assert controller.get_editor_property('main_mapping_context') == context
assert controller.get_editor_property('interaction_action') == interaction
audit = {'engine': unreal.SystemLibrary.get_engine_version(), 'interaction_keys': interact_keys, 'main_mappings': bindings,
         'hotbar': rows, 'scope': 'saved input assets and controller references; physical key presses await user play'}
(root / 'Docs/EliteRuneRewards/InputAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('ELITE_INPUT_ASSET_AUDIT_PASSED')
