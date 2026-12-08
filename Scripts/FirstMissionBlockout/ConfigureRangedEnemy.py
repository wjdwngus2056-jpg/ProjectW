"""첫 미션의 기존 화염 목표 액터만 원거리 역할로 설정한다. 목표·시드 참조는 보존한다."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
PURPOSE = '테스트용 임시 표현: 첫 미션 파이어 볼트의 고정 방향 예고·회피 가능한 직선 탄·명중.'


def save(obj):
    if isinstance(obj, unreal.Blueprint):
        obj.modify()
        unreal.BlueprintEditorLibrary.compile_blueprint(obj)
    unreal.EditorAssetLibrary.set_metadata_tag(obj, 'PrototypePurpose', PURPOSE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)


def blueprint(path, parent):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        bp = unreal.load_asset(path)
        bp.modify()
    else:
        folder, name = path.rsplit('/', 1)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = ASSETS.create_asset(name, folder, unreal.Blueprint, factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp, unreal.get_default_object(bp.generated_class())


projectile, projectile_cdo = blueprint('/Game/Actors/Projectile/BP_FireBolt', unreal.WBoltProjectile)
projectile_cdo.set_editor_property('initial_life_span', 3.0)
movement = projectile_cdo.get_editor_property('movement')
movement.set_editor_property('initial_speed', 650.0)
movement.set_editor_property('max_speed', 650.0)
movement.set_editor_property('projectile_gravity_scale', 0.0)
movement.set_editor_property('is_homing_projectile', False)
movement.set_editor_property('sweep_collision', True)
projectile_cdo.get_editor_property('mesh').set_material(0, unreal.load_asset('/Game/Actors/WorldObjects/Fire/Prototype/M_TestFire'))
save(projectile)

cue_path = ROOT / 'Content/AbilitySystem/Presentation/DT_AbilityCues.json'
rows = json.loads(cue_path.read_text(encoding='utf-8'))
fire_rows = [
    {'Name': 'FireBoltWindup', 'Effect': 'None', 'EffectScale': 0.025, 'Sound': 'None',
     'BeamMesh': '/Engine/BasicShapes/Cylinder.Cylinder',
     'BeamMaterial': '/Game/Actors/WorldObjects/Fire/Prototype/M_TestFire.M_TestFire'},
    {'Name': 'FireBoltLaunch', 'Effect': '/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst',
     'EffectScale': 0.12, 'Sound': 'None'},
    {'Name': 'FireBoltImpact', 'Effect': '/Niagara/DefaultAssets/Templates/Systems/RadialBurst.RadialBurst',
     'EffectScale': 0.4, 'Sound': 'None'},
]
fire_names = {r['Name'] for r in fire_rows}
rows = [r for r in rows if r['Name'] not in fire_names] + fire_rows
cue_path.write_text(json.dumps(rows, ensure_ascii=False, indent=4) + '\n', encoding='utf-8')
table = unreal.load_asset('/Game/AbilitySystem/Presentation/DT_AbilityCues')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(cue_path))
table.get_editor_property('asset_import_data').scripted_add_filename(str(cue_path), 0, '')
save(table)

ability, ability_cdo = blueprint('/Game/AbilitySystem/Bolts/AS_FireBolt', unreal.WAbility_Bolt)
ability_cdo.set_editor_property('ability_id', 'FireBolt')
tags = ability_cdo.get_editor_property('ability_tags')
tag = unreal.GameplayTag()
assert tag.import_text('(TagName="Skill.Element.Fire")')
ability_cdo.set_editor_property('ability_tags', unreal.GameplayTagLibrary.add_gameplay_tag(tags, tag))
ability_cdo.set_editor_property('projectile_class', projectile.generated_class())
ability_cdo.set_editor_property('base_cooldown_seconds', 1.8)
ability_cdo.set_editor_property('max_range', 1200.0)
ability_cdo.set_editor_property('windup_seconds', 0.65)
ability_cdo.set_editor_property('damage', 12.0)
ability_cdo.set_editor_property('suppression_power', 0.0)
ability_cdo.set_editor_property('additional_ignition_probability', 0.2)
for prop, row in [('windup_cue', 'FireBoltWindup'), ('launch_cue', 'FireBoltLaunch'), ('impact_cue', 'FireBoltImpact')]:
    handle = unreal.DataTableRowHandle()
    handle.set_editor_property('data_table', table)
    handle.set_editor_property('row_name', row)
    ability_cdo.set_editor_property(prop, handle)
save(ability)

profile_path = '/Game/AI/Prototype/DA_FirstMissionRanged'
profile = unreal.load_asset(profile_path) if unreal.EditorAssetLibrary.does_asset_exist(profile_path) else unreal.EditorAssetLibrary.duplicate_asset(
    '/Game/AI/Prototype/DA_PrototypeMelee', profile_path)
profile.modify()
profile.set_editor_property('move_speed', 170.0)
profile.set_editor_property('sight_radius', 1600.0)
profile.set_editor_property('sight_half_angle', 100.0)
save(profile)

world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
threat = next(a for a in actors if a.get_actor_label() == 'FM_DesignatedThreat02_Temporary')
assert isinstance(threat, unreal.WFlameMonster)
objective = threat.get_component_by_class(unreal.WMissionObjectiveComponent)
assert str(objective.get_editor_property('objective_id')) == 'First_Threat02'
threat.modify()
threat.set_editor_property('profile', profile)
skills = threat.get_component_by_class(unreal.WSkillComponent)
skills.modify()
skills.set_editor_property('basic_ability_class', ability.generated_class())
skills.set_editor_property('special_ability_class', None)

# commandlet 저장 전에 비동기 내비게이션 생성을 끝낸다. 기존 시드 배치 도구와 같은 저장 경계를 사용한다.
bounds = next(a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
    unreal.Vector(500, -250, 92), unreal.Vector(1200, 550, 92))
layout = next(a for a in actors if isinstance(a, unreal.WMissionSeedLayout))
for variant in layout.get_editor_property('variants'):
    for move in variant.get_editor_property('moves'):
        location = move.get_editor_property('anchor').get_actor_location()
        path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world,
            layout.get_editor_property('entry').get_actor_location(), location)
        assert path and path.is_valid() and not path.is_partial(), (variant.get_editor_property('variant_id'), location)
assert unreal.EditorLoadingAndSavingUtils.save_current_level()
unreal.log('FIRST_MISSION_RANGED_CONFIGURED: existing First_Threat02 actor, FireBolt, range=1200, windup=0.65, speed=650')
