"""첫 UI 에셋만 생성한다. 기존 화면/등록 행은 덮어쓰지 않는다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()


def widget(name, parent, compact=False):
    path = '/Game/UI/Mission/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class', parent)
    bp = assets.create_asset(name, '/Game/UI/Mission', unreal.WidgetBlueprint, factory)
    assert bp
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    if compact:
        unreal.get_default_object(bp.generated_class()).set_editor_property('compact_layout', True)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    unreal.EditorAssetLibrary.set_metadata_tag(bp, 'Purpose', '값 스냅샷 표시 계약. 네이티브 기본 UMG 배치는 디자인 교체용 초안.')
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
    return bp


widget('WBP_MissionHUD', unreal.WMissionHUDWidget)
widget('WBP_MissionHUD_Compact', unreal.WMissionHUDWidget, compact=True)
widget('WBP_MissionResult', unreal.WMissionResultWidget)
table_path = '/Game/UI/Data/DT_UIScreens'
if not unreal.EditorAssetLibrary.does_asset_exist(table_path):
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WUIScreenDefinition'))
    table = assets.create_asset('DT_UIScreens', '/Game/UI/Data', unreal.DataTable, factory)
    source = root / 'Content/UI/Data/DT_UIScreens.json'
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(source))
    assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
unreal.log('UISystem first assets configured; existing UI assets/rows preserved.')
