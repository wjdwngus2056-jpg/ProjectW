"""새 프로세스에서 태그/문구 원본과 두 화면의 실제 Designer 참조를 확인한다."""
from pathlib import Path
import csv
import io
import json
import unreal

root = Path(unreal.Paths.project_dir())
table = unreal.load_asset('/Game/UI/Data/DT_GameplayTagDisplay')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
assert rows == json.loads((root / 'Content/UI/Data/DT_GameplayTagDisplay.json').read_text(encoding='utf-8'))
source = list(csv.DictReader((root / 'Content/UI/Data/ST_Enhancement.csv').open(encoding='utf-8', newline='')))
strings = unreal.load_asset('/Game/UI/Data/ST_Enhancement')
stored = list(csv.DictReader(io.StringIO(unreal.WSkillTreeAssetBuilder.export_display_text(strings))))
source_text = {r['Key']: r['SourceString'] for r in source}
stored_text = {r['Key']: r['SourceString'] for r in stored}
assert source_text == stored_text, {key: (source_text.get(key), stored_text.get(key)) for key in
                                   set(source_text) | set(stored_text) if source_text.get(key) != stored_text.get(key)}
descriptions = {}
contracts = {
    '/Game/UI/Inventory/WBP_ItemSlot': ['TagLabel|TextBlock', 'EffectStateLabel|TextBlock'],
    '/Game/UI/Inventory/WBP_RuneSocket': ['ItemName|TextBlock', 'ActiveMark|Image'],
    '/Game/UI/Inventory/WBP_CircleSkillSlot': ['TagLabel|TextBlock'],
    '/Game/UI/Inventory/WBP_RuneLink': ['ActiveGlow|Overlay', 'InactiveLine|Image', 'OuterGlow|Image', 'Core|Image'],
    '/Game/UI/SkillTree/WBP_SkillTreeNode': ['NodeTags|TextBlock']
}
for path, expected in contracts.items():
    bp = unreal.load_asset(path)
    widgets = list(unreal.WSkillTreeAssetBuilder.describe_designer(bp))
    assert all(any(w.startswith(name) for w in widgets) for name in expected), path
    descriptions[path] = widgets
for path in ['/Game/UI/Inventory/WBP_Inventory', '/Game/UI/SkillTree/WBP_SkillTree']:
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(bp.generated_class())
    assert cdo.get_editor_property('rune_socket_class').get_name() == 'WBP_RuneSocket_C'
    assert cdo.get_editor_property('circle_skill_slot_class').get_name() == 'WBP_CircleSkillSlot_C'
    assert cdo.get_editor_property('rune_link_class').get_name() == 'WBP_RuneLink_C'
audit = {'tag_rows': rows, 'text_keys': len(source), 'designer': descriptions,
         'scope': 'stored source equality and Designer contracts; actual mouse play remains user check'}
(root / 'Saved/RuneTagUIAssetAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('RuneTagUI saved data and Designer audit PASSED.')

# 기존 네 등급 저장본/JSON/재임포트 계약도 같은 읽기 전용 프로세스에서 확인한다.
import runpy
runpy.run_path(str(root / 'Scripts/RuneDefinitions/Inspect.py'))
