"""연출 테이블을 만들고 테스트 Bolt와 화재 BP의 빈 연출 설정만 채운다."""
from pathlib import Path
import unreal

table_path = '/Game/AbilitySystem/Presentation/DT_AbilityCues'
if unreal.EditorAssetLibrary.does_asset_exist(table_path):
    table = unreal.load_asset(table_path)
else:
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/ProjectW.WAbilityCueRow'))
    assets = unreal.AssetToolsHelpers.get_asset_tools()
    table = assets.create_asset('DT_AbilityCues', '/Game/AbilitySystem/Presentation', unreal.DataTable, factory)
    source = Path(unreal.Paths.project_dir()) / 'Content/AbilitySystem/Presentation/DT_AbilityCues.json'
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(source))
    unreal.EditorAssetLibrary.set_metadata_tag(table, 'Purpose', '테스트용 Bolt 명중 연출. 교체 후 같은 행을 사용한다.')
    assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)

assert 'WaterBoltImpact' in [str(name) for name in unreal.DataTableFunctionLibrary.get_data_table_row_names(table)]
bolt = unreal.load_asset('/Game/AbilitySystem/Bolts/AS_Test_Bolt')
defaults = unreal.get_default_object(bolt.generated_class())
current = defaults.get_editor_property('impact_cue')
if current.get_editor_property('data_table') is None and str(current.get_editor_property('row_name')) == 'None':
    cue = unreal.DataTableRowHandle()
    cue.set_editor_property('data_table', table)
    cue.set_editor_property('row_name', 'WaterBoltImpact')
    bolt.modify()
    defaults.set_editor_property('impact_cue', cue)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bolt, only_if_is_dirty=False)

fire_folder = '/Game/Actors/WorldObjects/Fire/Prototype/'
ash = unreal.load_asset(fire_folder + 'M_TestAsh')
assert ash
for name in ('BP_TestFireSource', 'BP_TestFlammableTile'):
    blueprint = unreal.load_asset(fire_folder + name)
    fire_defaults = unreal.get_default_object(blueprint.generated_class())
    if fire_defaults.get_editor_property('ash_material') is None:
        blueprint.modify()
        fire_defaults.set_editor_property('ash_material', ash)
        assert unreal.EditorAssetLibrary.save_loaded_asset(blueprint, only_if_is_dirty=False)

unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')
changed = False
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    if isinstance(actor, unreal.WFireSource):
        legacy_name = 'TestFireStatus'
        if actor.get_editor_property('ash_material') is None:
            actor.modify()
            actor.set_editor_property('ash_material', ash)
            changed = True
    elif isinstance(actor, unreal.WAICharacter):
        legacy_name = 'PrototypeStatus'
    else:
        continue

    # 이전 맵에 직렬화된 진단 텍스트만 제거한다. 구조 및 탈출 지점 표식은 유지한다.
    for component in actor.get_components_by_class(unreal.TextRenderComponent):
        if component.get_name() == legacy_name:
            actor.modify()
            component.modify()
            component.destroy_component(actor)
            changed = True

if changed:
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()

unreal.log('Presentation configuration ready: DT_AbilityCues, test Bolt and ash materials.')
