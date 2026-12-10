"""한글 태그 사전·표시 문구·광륜 선과 항목 Designer를 저장한다. 실행/진행 데이터는 바꾸지 않는다."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
tools = unreal.AssetToolsHelpers.get_asset_tools()
purpose = '테스트용 임시 UI: 공용 태그 표시·현재 장착의 실제 강화 활성 연결. 진행 중 실행은 소급 변경하지 않음.'


def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


path = '/Game/UI/Data/DT_GameplayTagDisplay'
if not unreal.EditorAssetLibrary.does_asset_exist(path):
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WGameplayTagDisplay'))
    table = tools.create_asset('DT_GameplayTagDisplay', '/Game/UI/Data', unreal.DataTable, factory)
    source = root / 'Content/UI/Data/DT_GameplayTagDisplay.json'
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(source))
    table.get_editor_property('asset_import_data').scripted_add_filename(str(source), 0, '')
    save(table)
table = unreal.load_asset(path)
source = root / 'Content/UI/Data/DT_GameplayTagDisplay.json'
source.write_text(json.dumps(json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)),
                             ensure_ascii=False, indent=2) + '\n', encoding='utf-8')

strings_path = '/Game/UI/Data/ST_Enhancement'
if not unreal.EditorAssetLibrary.does_asset_exist(strings_path):
    strings = tools.create_asset('ST_Enhancement', '/Game/UI/Data', unreal.StringTable, unreal.StringTableFactory())
    assert unreal.WSkillTreeAssetBuilder.import_display_text(strings, str(root / 'Content/UI/Data/ST_Enhancement.csv'))
    save(strings)


def widget(name, parent, kind):
    path = '/Game/UI/Inventory/' + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        factory = unreal.WidgetBlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = tools.create_asset(name, '/Game/UI/Inventory', unreal.WidgetBlueprint, factory)
        assert unreal.WSkillTreeAssetBuilder.build_designer(bp, kind, None)
        unreal.EditorAssetLibrary.set_metadata_tag(bp, 'Purpose', purpose)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        save(bp)
    return unreal.load_asset(path)


socket = widget('WBP_RuneSocket', unreal.WItemSlotWidget, 'RuneSocket')
skill = widget('WBP_CircleSkillSlot', unreal.WCircleSkillSlotWidget, 'CircleSkill')
line = widget('WBP_RuneLink', unreal.WRuneLinkWidget, 'RuneLink')
for path, kind in [('/Game/UI/Inventory/WBP_ItemSlot', 'Item'), ('/Game/UI/SkillTree/WBP_SkillTreeNode', 'Node')]:
    bp = unreal.load_asset(path)
    assert unreal.WSkillTreeAssetBuilder.upgrade_rune_presentation(bp, kind)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)

for path in ['/Game/UI/Inventory/WBP_Inventory', '/Game/UI/SkillTree/WBP_SkillTree']:
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.modify()
    cdo.set_editor_property('rune_socket_class', socket.generated_class())
    cdo.set_editor_property('circle_skill_slot_class', skill.generated_class())
    cdo.set_editor_property('rune_link_class', line.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
unreal.log('RuneTagUI configured: Korean tag dictionary, StringTable, shared skill/socket Designer and active glow lines.')
