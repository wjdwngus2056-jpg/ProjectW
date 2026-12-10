"""에디터 API로 최초 Designer·프로필·단일 엘리트 검증 사례를 저장한다. 기존 Designer는 보존한다."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
PURPOSE = '테스트용 임시 UI/보상: 엘리트 처치→고정 후보 3개→하나 지급→써클 장착 검증. 정식 아트/밸런스 아님.'


def save(asset):
    unreal.EditorAssetLibrary.set_metadata_tag(asset, 'Purpose', PURPOSE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def export(table, source, indent=2):
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    source.write_text(json.dumps(rows, ensure_ascii=False, indent=indent) + '\n', encoding='utf-8')


def add(bp, cls, name, parent='None'):
    result = unreal.EditorUtilityLibrary.add_source_widget(bp, cls, name, parent)
    assert result, name
    return result


def text(bp, name, parent, value='', size=16, color=(0.94, 0.9, 0.77, 1)):
    result = add(bp, unreal.TextBlock, name, parent)
    result.set_text(value)
    result.set_auto_wrap_text(True)
    font = result.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset('/Engine/EngineFonts/Roboto'))
    font.set_editor_property('size', size)
    result.set_font(font)
    result.set_color_and_opacity(unreal.SlateColor(specified_color=unreal.LinearColor(*color)))
    result.set_visibility(unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    return result


def place(widget, x, y, width, height):
    slot = widget.get_editor_property('slot')
    slot.set_position(unreal.Vector2D(x, y))
    slot.set_size(unreal.Vector2D(width, height))


def button(bp, name, parent, caption):
    result = add(bp, unreal.Button, name, parent)
    result.set_background_color(unreal.LinearColor(0.06, 0.32, 0.3, 1))
    label = text(bp, name + 'Label', name, caption, 18)
    label.set_auto_wrap_text(False)
    label.set_editor_property('justification', unreal.TextJustify.CENTER)
    return result


def widget(name, parent, build):
    path = '/Game/UI/Rewards/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.WidgetBlueprintFactory()
    factory.set_editor_property('parent_class', unreal.UserWidget)
    bp = TOOLS.create_asset(name, '/Game/UI/Rewards', unreal.WidgetBlueprint, factory)
    build(bp)
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
    return bp


def card(bp):
    frame = add(bp, unreal.Border, 'Frame')
    frame.set_brush_color(unreal.LinearColor(0.025, 0.09, 0.1, 1))
    frame.set_padding(unreal.Margin(8, 8, 8, 8))
    size = add(bp, unreal.SizeBox, 'CardSize', 'Frame')
    size.set_width_override(242)
    size.set_height_override(636)
    layout = add(bp, unreal.CanvasPanel, 'CardLayout', 'CardSize')
    icon = add(bp, unreal.Image, 'RuneIcon', 'CardLayout')
    place(icon, 0, 0, 56, 56)
    place(text(bp, 'RuneName', 'CardLayout', size=20), 64, 0, 176, 58)
    place(text(bp, 'RarityText', 'CardLayout', size=16, color=(0.4, 0.96, 0.86, 1)), 0, 65, 220, 26)
    place(text(bp, 'DescriptionText', 'CardLayout', size=14), 0, 98, 220, 85)
    place(text(bp, 'EffectsHeading', 'CardLayout', '얻는 효과', 15, (0.48, 0.9, 0.84, 1)), 0, 189, 220, 24)
    place(text(bp, 'EffectsText', 'CardLayout', size=18), 0, 216, 220, 66)
    place(text(bp, 'ConditionsHeading', 'CardLayout', '대상 태그 조건', 15, (0.48, 0.9, 0.84, 1)), 0, 291, 220, 24)
    place(text(bp, 'ConditionsText', 'CardLayout', size=14), 0, 320, 220, 70)
    place(text(bp, 'CompatibleHeading', 'CardLayout', '강화할 수 있는 술법', 15, (0.48, 0.9, 0.84, 1)), 0, 397, 220, 24)
    place(text(bp, 'CompatibleSkillsText', 'CardLayout', size=15), 0, 425, 220, 126)
    place(button(bp, 'ChooseButton', 'CardLayout', '이 강화석 받기'), 0, 570, 226, 46)


card_bp = widget('WBP_RuneRewardCard', unreal.WRuneRewardCardWidget, card)


def screen(bp):
    shade = add(bp, unreal.Border, 'Shade')
    shade.set_brush_color(unreal.LinearColor(0.007, 0.018, 0.025, 0.98))
    scale = add(bp, unreal.ScaleBox, 'ScreenScale', 'Shade')
    size = add(bp, unreal.SizeBox, 'ScreenSize', 'ScreenScale')
    size.set_width_override(1400)
    size.set_height_override(900)
    layout = add(bp, unreal.CanvasPanel, 'Layout', 'ScreenSize')
    place(text(bp, 'Title', 'Layout', '엘리트 보상 · 강화석 하나 선택', 30), 40, 22, 1240, 48)
    place(text(bp, 'ChoiceHelp', 'Layout', '선택한 하나만 보관함에 들어갑니다. 닫았다 열어도 같은 후보를 보여줍니다.', 18), 40, 76, 1300, 32)
    place(text(bp, 'EquipHelp', 'Layout', '받은 뒤 [I]에서 강화할 술법과 같은 써클에 넣으세요. 아래 목록은 태그와 지원 스탯을 모두 확인한 결과입니다.', 17), 40, 113, 1300, 40)
    overlay = add(bp, unreal.Overlay, 'CandidateArea', 'Layout')
    place(overlay, 25, 164, 1350, 652)
    candidates = add(bp, unreal.HorizontalBox, 'CandidateList', 'CandidateArea')
    slot = candidates.get_editor_property('slot')
    slot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
    slot.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    message = text(bp, 'InventoryFullMessage', 'Layout', '보관함이 가득 찼습니다. 닫고 [I]에서 빈 보관칸을 만든 뒤 다시 선택하세요. 후보는 유지됩니다.', 17, (1, 0.65, 0.3, 1))
    place(message, 40, 822, 1100, 54)
    message.set_visibility(unreal.SlateVisibility.COLLAPSED)
    place(text(bp, 'PrototypeNotice', 'Layout', '테스트용 임시 UI · 수치와 확률은 검증용 조정값', 14), 40, 875, 1050, 24)
    place(button(bp, 'CloseButton', 'Layout', '나중에 선택 [Esc]'), 1130, 834, 230, 46)


screen_bp = widget('WBP_RuneReward', unreal.WRuneRewardWidget, screen)
cdo = unreal.get_default_object(screen_bp.generated_class())
if not cdo.get_editor_property('card_class'):
    cdo.set_editor_property('card_class', card_bp.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(screen_bp)
    save(screen_bp)

# 정적 표현은 저장된 BP/재질을 편집한다. 런타임은 에셋을 생성하거나 다시 구성하지 않는다.
material_path = '/Game/Items/Rewards/M_EliteRewardGlow'
if not unreal.EditorAssetLibrary.does_asset_exist(material_path):
    material = TOOLS.create_asset('M_EliteRewardGlow', '/Game/Items/Rewards', unreal.Material, unreal.MaterialFactoryNew())
    color = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
    color.set_editor_property('constant', unreal.LinearColor(0.3, 3.0, 1.8, 1))
    unreal.MaterialEditingLibrary.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.MaterialEditingLibrary.recompile_material(material)
    save(material)

pickup_path = '/Game/Items/Rewards/BP_EliteRuneReward'
if not unreal.EditorAssetLibrary.does_asset_exist(pickup_path):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.WRuneRewardPickup)
    bp = TOOLS.create_asset('BP_EliteRuneReward', '/Game/Items/Rewards', unreal.Blueprint, factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    obj = unreal.get_default_object(bp.generated_class())
    obj.set_editor_property('interaction_text', '강화석 보상 선택')
    obj.get_editor_property('stone').set_material(0, unreal.load_asset(material_path))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
pickup = unreal.load_asset(pickup_path)

drop_path = '/Game/Items/Data/DT_RuneDrops'
if not unreal.EditorAssetLibrary.does_asset_exist(drop_path):
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WRuneDropProfile'))
    drops = TOOLS.create_asset('DT_RuneDrops', '/Game/Items/Data', unreal.DataTable, factory)
    initial = [{'Name': 'Elite.Validation', 'CandidateCount': 3,
                'RarityChances': [{'Rarity': tier, 'Chance': chance} for tier, chance in
                                  [('Common', 60), ('Rare', 25), ('Epic', 12), ('Legendary', 3)]],
                'Entries': [{'RuneId': identifier, 'Weight': 100} for identifier in
                            ['Rune.WaterPressure', 'Rune.WaterJet', 'Rune.WaterPressureMastery', 'Rune.FirstAidMastery']],
                'PickupClass': pickup.generated_class().get_path_name()}]
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(drops, json.dumps(initial))
    save(drops)
drops = unreal.load_asset(drop_path)
source = ROOT / 'Content/Items/Data/DT_RuneDrops.json'
export(drops, source)
drops.get_editor_property('asset_import_data').scripted_add_filename(str(source), 0, '')
save(drops)

registry = unreal.load_asset('/Game/UI/Data/DT_UIScreens')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(registry))
if not any(row['Name'] == 'Items.RuneReward' for row in rows):
    rows.append({'Name': 'Items.RuneReward', 'Layer': 'Menu', 'WidgetClass': screen_bp.generated_class().get_path_name(), 'ZOrder': 30})
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(registry, json.dumps(rows, ensure_ascii=False))
    save(registry)
export(registry, ROOT / 'Content/UI/Data/DT_UIScreens.json')

strings = unreal.load_asset('/Game/UI/Data/ST_Enhancement')
assert unreal.WSkillTreeAssetBuilder.import_display_text(strings, str(ROOT / 'Content/UI/Data/ST_Enhancement.csv'))
save(strings)

missions = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(missions))
for row in rows:
    if row['Name'] == 'Mission_FirstCourtyard':
        row['bGrantDevelopmentItems'] = False
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(missions, json.dumps(rows, ensure_ascii=False))
save(missions)
export(missions, ROOT / 'Content/Mission/Data/DT_MissionDefinition.json', indent=4)

world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
threat = next(a for a in actors if a.get_actor_label() == 'FM_DesignatedThreat01_Temporary')
objective = threat.get_component_by_class(unreal.WMissionObjectiveComponent)
assert str(objective.get_editor_property('objective_id')) == 'First_Threat01'
reward = threat.get_component_by_class(unreal.WEliteRuneRewardComponent)
assert reward
threat.modify()
reward.modify()
reward.set_editor_property('elite', True)
handle = unreal.DataTableRowHandle(data_table=drops, row_name='Elite.Validation')
reward.set_editor_property('reward_profile', handle)
reward.set_editor_property('use_fixed_seed', True)
reward.set_editor_property('reward_seed', 2701)
unreal.EditorAssetLibrary.set_metadata_tag(threat, 'EliteRewardValidation', 'First_Threat01 only; all other normal actors and objectives preserved')
# 기존 맵과 같은 내비게이션 저장 경계를 거친다.
bounds = next(a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(8400, 6000, 1000), unreal.Vector(500, -250, 92), unreal.Vector(1200, 550, 92), 2)
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
unreal.log('ELITE_RUNE_REWARDS_CONFIGURED: Designer WBP, four-tier drop profile, explicit First_Threat01, no free samples in courtyard.')
