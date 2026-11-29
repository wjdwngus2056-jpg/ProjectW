"""테스트용 속성 스킬·가연성 소품/타일·화염 몬스터 구성. 이전 E 진압을 대체한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
assets = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
purpose = '테스트용 임시 표현: Water 스킬 진압·확산·연소 내구도·재. 화재 진압은 미션 완료 조건에서 제외.'


def save(obj):
    if isinstance(obj, unreal.Blueprint):
        # CDO 변경을 생성 클래스/배치 템플릿에 반영한 뒤 저장한다.
        obj.modify()
        unreal.BlueprintEditorLibrary.compile_blueprint(obj)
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
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp, unreal.get_default_object(bp.generated_class())


def material(name, color, emissive=False):
    path = '/Game/Actors/WorldObjects/Fire/Prototype/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        obj = unreal.load_asset(path)
    else:
        obj = assets.create_asset(name, path.rsplit('/', 1)[0], unreal.Material, unreal.MaterialFactoryNew())
        node = unreal.MaterialEditingLibrary.create_material_expression(obj, unreal.MaterialExpressionConstant3Vector)
        node.set_editor_property('constant', unreal.LinearColor(*color, 1))
        unreal.MaterialEditingLibrary.connect_material_property(node, '', unreal.MaterialProperty.MP_BASE_COLOR)
        if emissive:
            unreal.MaterialEditingLibrary.connect_material_property(node, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        unreal.MaterialEditingLibrary.recompile_material(obj)
    save(obj)
    return obj


# 스킬의 실행 클래스를 교체하지 않고 해당 테스트 정의에 Water 태그만 추가한다.
water_tag = unreal.GameplayTag()
assert water_tag.import_text('(TagName="Skill.Element.Water")')
for path in ['/Game/AbilitySystem/Bolts/AS_Test_Bolt', '/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse']:
    bp = unreal.load_asset(path)
    bp.modify()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo = unreal.get_default_object(bp.generated_class())
    tags = cdo.get_editor_property('ability_tags')
    tags = unreal.GameplayTagLibrary.add_gameplay_tag(tags, water_tag)
    assert 'Skill.Element.Water' in tags.export_text()
    cdo.set_editor_property('ability_tags', tags)
    save(bp)

# 별도 진압 액션을 제거하고 이전 기본 상호작용 E를 복구한다. 좌/우클릭은 보존한다.
controller_bp = unreal.load_asset('/Game/Core/Framework/PlayerController/BP_WPlayerController')
controller_bp.modify()
unreal.BlueprintEditorLibrary.compile_blueprint(controller_bp)
controller = unreal.get_default_object(controller_bp.generated_class())
context = controller.get_editor_property('main_mapping_context')
context.modify()
old_action_path = '/Game/Input/InputAction/IA_W_Suppression'
old_action = unreal.load_asset(old_action_path) if unreal.EditorAssetLibrary.does_asset_exist(old_action_path) else None
if old_action:
    context.unmap_all_keys_from_action(old_action)
interaction = controller.get_editor_property('interaction_action')
context.unmap_all_keys_from_action(interaction)
remaining = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
assert all(str(m.get_editor_property('key').get_editor_property('key_name')) != 'E' for m in remaining), '별도 사용자 E 할당을 덮어쓰지 않음'
key = unreal.Key()
key.set_editor_property('key_name', 'E')
context.map_key(interaction, key)
save(context)
save(controller_bp)
# 네이티브 도구 컴포넌트가 제거된 플레이어 BP도 최신 부모 상태로 저장한다.
player_bp = unreal.load_asset('/Game/Actors/Character/BP_PlayerCharacter')
unreal.BlueprintEditorLibrary.compile_blueprint(player_bp)
save(player_bp)

flame_mat = material('M_TestFire', (1, 0.12, 0.01), True)
fuel_mat = material('M_TestFuel', (0.28, 0.11, 0.025))
ash_mat = material('M_TestAsh', (0.025, 0.025, 0.025))
water_mat = material('M_TestWater', (0.02, 0.4, 1), True)
bolt_bp = unreal.load_asset('/Game/Actors/Projectile/BP_Test_Bolt')
unreal.get_default_object(bolt_bp.generated_class()).get_editor_property('mesh').set_material(0, water_mat)
save(bolt_bp)


def flammable_blueprint(path, ground):
    bp, cdo = blueprint(path, unreal.WFireSource)
    cdo.set_editor_property('ground_tile', ground)
    cdo.set_editor_property('ash_material', ash_mat)
    cdo.get_editor_property('body').set_material(0, fuel_mat)
    cdo.get_editor_property('body').set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
    cdo.get_editor_property('flame_visual').set_material(0, flame_mat)
    cdo.get_editor_property('ash_visual').set_material(0, ash_mat)
    cdo.get_editor_property('fire_state').set_editor_property('starts_burning', False)
    if ground:
        # 표현의 높이·크기만 바꾼다. 타일의 실제 바닥 충돌과 화염 판정은 별개다.
        cdo.get_editor_property('flame_visual').set_relative_location(unreal.Vector(0, 0, 90), False, False)
        cdo.get_editor_property('flame_visual').set_relative_scale3d(unreal.Vector(1.5, 1.5, 0.55))
        cdo.get_editor_property('ash_visual').set_relative_location(unreal.Vector(0, 0, 60), False, False)
        cdo.get_editor_property('ash_visual').set_relative_scale3d(unreal.Vector(2, 2, 0.08))
        cdo.get_editor_property('status_text').set_editor_property('world_size', 18)
    save(bp)
    return bp


object_bp = flammable_blueprint('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFireSource', False)
tile_bp = flammable_blueprint('/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFlammableTile', True)
flame_bp, flame_cdo = blueprint('/Game/Actors/AI/Prototype/BP_PrototypeFlameThreat', unreal.WFlameMonster)
flame_cdo.set_editor_property('profile', unreal.load_asset('/Game/AI/Prototype/DA_PrototypeMelee'))
flame_cdo.get_editor_property('skills').set_editor_property('basic_ability_class', unreal.load_asset('/Game/AbilitySystem/Prototype/AS_PrototypeMelee').generated_class())
flame_cdo.get_editor_property('prototype_body').set_material(0, flame_mat)
save(flame_bp)

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(root / 'Content/Mission/Data/DT_MissionDefinition.json'))
# JSON 원본 기록도 함께 갱신하여 다음 에디터 시작 때 같은 내용을 자동 재임포트하지 않게 한다.
table.get_editor_property('asset_import_data').scripted_add_filename(str(root / 'Content/Mission/Data/DT_MissionDefinition.json'), 0, '')
save(table)
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')


def placed(label, cls, position, scale=(1, 1, 1), replace=False):
    matches = [a for a in editor.get_all_level_actors() if a.get_actor_label() == label]
    assert len(matches) <= 1, f'중복 사용자 배치는 보존하고 중단: {label}'
    if matches and (replace or matches[0].get_class() != cls):
        # 이전 작업에서 만든 정확한 테스트 라벨만 교체한다. 다른 배치는 삭제하지 않는다.
        assert editor.destroy_actor(matches[0])
        matches = []
    actor = matches[0] if matches else editor.spawn_actor_from_class(cls, unreal.Vector(*position))
    assert actor.get_class() == cls, (label, actor.get_class(), cls)
    actor.set_actor_label(label)
    actor.set_actor_location(unreal.Vector(*position), False, False)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    return actor


for i, position in enumerate([(1480, 0, 70), (1450, 460, 70), (1450, -460, 70)], 1):
    obj = placed(f'TEST_FireSource{i:02}', object_bp.generated_class(), position, (1.2, 1.2, 1.4), replace=True)
    obj.get_component_by_class(unreal.WFireStateComponent).set_editor_property('starts_burning', i == 1)

for x in range(3):
    for y in range(3):
        tile = placed(f'TEST_FlammableTile{x}{y}', tile_bp.generated_class(), (900 + 220*x, -240 + 240*y, 0), (2.2, 2.4, 0.2), replace=True)
        assert tile.get_editor_property('ground_tile'), (tile.get_path_name(), tile.get_class().get_path_name())
        tile.get_component_by_class(unreal.WFireStateComponent).set_editor_property('starts_burning', x == 1 and y == 1)

sample = placed('TEST_BurnoutSample', object_bp.generated_class(), (430, -440, 50))
sample_state = sample.get_component_by_class(unreal.WFireStateComponent)
sample_state.set_editor_property('starts_burning', True)
sample_state.set_editor_property('maximum_burn_resistance', 20)

monster = placed('TEST_CombatThreat01', flame_bp.generated_class(), (1150, 0, 100), replace=True)
monster.set_actor_rotation(unreal.Rotator(0, 180, 0), False)
monster.get_component_by_class(unreal.WMissionObjectiveComponent).set_editor_property('objective_id', 'DefeatThreat01')
monster.get_component_by_class(unreal.WMissionObjectiveComponent).set_editor_property('prerequisite_objective_ids', ['RescueCitizen'])

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.EditorAssetLibrary.set_metadata_tag(world, 'FireSuppressionPrototypePurpose', purpose)
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
if old_action:
    assert unreal.EditorAssetLibrary.delete_asset(old_action_path)

actors = editor.get_all_level_actors()
objectives = [a.get_component_by_class(unreal.WMissionObjectiveComponent) for a in actors]
ids = [str(c.get_editor_property('objective_id')) for c in objectives if c]
assert sorted(ids) == sorted(['RescueCitizen', 'DefeatThreat01', 'DefeatThreat02', 'DefeatThreat03'])
surfaces = [a for a in actors if a.get_component_by_class(unreal.WFireStateComponent)]
assert len(surfaces) == 13
audit = {'objective_ids': ids, 'flammable_surfaces': len(surfaces), 'flame_monster': monster.get_path_name(),
         'mission_fire_requirement': False, 'manual_play': 'pending after editor build; no gameplay automation or packaging'}
(root / 'Saved/SkillFireConfiguredAssets.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SkillFire configured: Water Bolt/Area, thirteen flammable surfaces, flame monster, four objectives and E interaction')
