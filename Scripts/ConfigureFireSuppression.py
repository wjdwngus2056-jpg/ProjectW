"""테스트용 E 진압 입력·화재 도형 3개·지정 탈출 지점 구성. 기존 구조/전투 배치를 보존한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
purpose = '테스트용 임시 화재/탈출 표현. 누적 진압·실제 탈출 수락 검증. 정식 호스/마법/화재 이펙트·HUD로 교체.'


def save(obj):
    unreal.EditorAssetLibrary.set_metadata_tag(obj, 'PrototypePurpose', purpose)
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)


def blueprint(path, parent):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        bp = unreal.load_asset(path)
    else:
        folder, name = path.rsplit('/', 1)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = assets.create_asset(name, folder, unreal.Blueprint, factory)
    assert bp
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp


# 신규 액션은 누름 유지용 Bool이다. 기존 E 상호작용은 설계 기본안 F로 옮기며 좌/우클릭은 보존한다.
action_path = '/Game/Input/InputAction/IA_W_Suppression'
action = unreal.load_asset(action_path) if unreal.EditorAssetLibrary.does_asset_exist(action_path) else unreal.EditorAssetLibrary.duplicate_asset(
    '/Game/Input/InputAction/IA_W_BasicAttack', action_path)
action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)
action.set_editor_property('triggers', [])
action.set_editor_property('modifiers', [])
save(action)
controller_bp = unreal.load_asset('/Game/Core/Framework/PlayerController/BP_WPlayerController')
controller_bp.modify()
unreal.BlueprintEditorLibrary.compile_blueprint(controller_bp)
controller = unreal.get_default_object(controller_bp.generated_class())
controller.set_editor_property('suppression_action', action)
context = controller.get_editor_property('main_mapping_context')
context.modify()
context.unmap_all_keys_from_action(action)
existing_mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
interaction = controller.get_editor_property('interaction_action')
e_mappings = [m for m in existing_mappings if str(m.get_editor_property('key').get_editor_property('key_name')) == 'E']
assert all(m.get_editor_property('action') == interaction for m in e_mappings), 'E에 별도 사용자 액션 존재: 자동 변경하지 않음'
if e_mappings:
    assert all(str(m.get_editor_property('key').get_editor_property('key_name')) != 'F' for m in existing_mappings), '기존 F 할당 충돌'
    context.unmap_all_keys_from_action(interaction)
    interaction_key = unreal.Key()
    interaction_key.set_editor_property('key_name', 'F')
    context.map_key(interaction, interaction_key)
key = unreal.Key()
key.set_editor_property('key_name', 'E')
context.map_key(action, key)
save(context)
save(controller_bp)

# 도형·색상은 교체 가능한 테스트 에셋이며 강도나 진압 판정을 결정하지 않는다.
material_path = '/Game/Actors/WorldObjects/Fire/Prototype/M_TestFire'
if unreal.EditorAssetLibrary.does_asset_exist(material_path):
    material = unreal.load_asset(material_path)
else:
    material = assets.create_asset('M_TestFire', '/Game/Actors/WorldObjects/Fire/Prototype', unreal.Material, unreal.MaterialFactoryNew())
    color = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
    color.set_editor_property('constant', unreal.LinearColor(1, 0.12, 0.01, 1))
    unreal.MaterialEditingLibrary.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    unreal.MaterialEditingLibrary.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.MaterialEditingLibrary.recompile_material(material)
save(material)
fire_bp = blueprint('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFireSource', unreal.WFireSource)
fire_cdo = unreal.get_default_object(fire_bp.generated_class())
fire_cdo.get_editor_property('body').set_material(0, material)
save(fire_bp)
exit_bp = blueprint('/Game/Mission/Extraction/BP_TestExtractionPoint', unreal.WMissionExtractionPoint)
save(exit_bp)

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(root / 'Content/Mission/Data/DT_MissionDefinition.json'))
save(table)
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')


def placed(label, bp, position):
    matches = [a for a in editor.get_all_level_actors() if a.get_actor_label() == label]
    assert len(matches) <= 1, f'중복 사용자 배치는 보존하고 중단: {label}'
    actor = matches[0] if matches else editor.spawn_actor_from_class(bp.generated_class(), unreal.Vector(*position))
    assert actor.get_class() == bp.generated_class()
    actor.set_actor_label(label)
    return actor


requires = ['DefeatThreat01', 'DefeatThreat02', 'DefeatThreat03']
for i, position in enumerate([(1470, 0, 100), (1420, 450, 100), (1420, -450, 100)], 1):
    fire = placed(f'TEST_FireSource{i:02}', fire_bp, position)
    objective = fire.get_component_by_class(unreal.WMissionObjectiveComponent)
    objective.set_editor_property('objective_id', f'SuppressFire{i:02}')
    objective.set_editor_property('prerequisite_objective_ids', requires)
exit_point = placed('TEST_StationExtraction', exit_bp, (-300, -400, 8))
exit_point.set_editor_property('extraction_id', 'StationExit')

world = worlds.get_editor_world()
unreal.EditorAssetLibrary.set_metadata_tag(world, 'FireSuppressionPrototypePurpose', purpose)
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
objectives = [a.get_component_by_class(unreal.WMissionObjectiveComponent) for a in editor.get_all_level_actors()]
ids = [str(c.get_editor_property('objective_id')) for c in objectives if c]
expected = ['RescueCitizen'] + requires + [f'SuppressFire{i:02}' for i in range(1, 4)]
assert sorted(ids) == sorted(expected)
audit = {'objective_ids': ids, 'extraction': exit_point.get_path_name(),
         'definition': json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)),
         'temporary_content': True, 'manual_play': 'pending: one editor play window; no cooking/packaging'}
(root / 'Saved/FireSuppressionConfiguredAssets.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('FireSuppression saved: seven unique objectives, E hold, three fires and registered extraction point')
