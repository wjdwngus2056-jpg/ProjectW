"""첫 미션은 읽기 전용으로 보존하고 별도 첫 보스 검증 미션/데이터 전용 BP를 구성한다."""
import hashlib
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
MAP = '/Game/Level/L_FirstBoss_Validation'
PURPOSE = '테스트용 임시 표현: 첫 보스 세 패턴, 공용 예고 데이터와 보스 필수 목표·탈출 검증. 최종 아트 아님.'
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
PRESERVE = ['Content/Level/L_FirstMission_Blockout.umap', 'Content/Level/L_Prototype_Mission.umap',
            'Content/Level/L_Prototype_FireStation.umap', 'Content/AbilitySystem/Bolts/AS_FireBolt.uasset',
            'Content/AI/Prototype/DA_FirstMissionRanged.uasset']
BEFORE = {p: hashlib.sha256((ROOT / p).read_bytes()).hexdigest() for p in PRESERVE}


def save(asset):
    if isinstance(asset, unreal.Blueprint):
        unreal.BlueprintEditorLibrary.compile_blueprint(asset)
    unreal.EditorAssetLibrary.set_metadata_tag(asset, 'PrototypePurpose', PURPOSE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def blueprint(path, parent=None, source=None):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        bp = unreal.load_asset(path)
    elif source:
        bp = unreal.EditorAssetLibrary.duplicate_asset(source, path)
    else:
        folder, name = path.rsplit('/', 1)
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = ASSETS.create_asset(name, folder, unreal.Blueprint, factory)
    assert bp
    bp.modify()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp, unreal.get_default_object(bp.generated_class())


tile, tile_cdo = blueprint('/Game/Actors/Fire/Boss/BP_TemporaryBossFireTile', unreal.WTemporaryFireTile)
tile_cdo.get_component_by_class(unreal.WFirePresentationComponent).set_editor_property(
    'flame_system', unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop'))
tile_cdo.get_editor_property('body').set_material(0, unreal.load_asset('/Game/Actors/Fire/Materials/MI_FireGround'))
tile_cdo.get_editor_property('flame_visual').set_material(0, unreal.load_asset('/Game/Actors/WorldObjects/Fire/Prototype/M_TestFire'))
save(tile)

cues = unreal.load_asset('/Game/AbilitySystem/Presentation/DT_AbilityCues')
impact = unreal.DataTableRowHandle(data_table=cues, row_name='FireBoltImpact')
explosion, cdo = blueprint('/Game/AbilitySystem/Boss/AS_FirstBossExplosion', unreal.WAbility_RadialExplosion)
for key, value in {'radius': 600.0, 'windup_seconds': 1.15, 'damage': 20.0, 'base_cooldown_seconds': 5.0,
                   'use_range': 650.0, 'impact_cue': impact}.items():
    cdo.set_editor_property(key, value)
save(explosion)

burst, cdo = blueprint('/Game/AbilitySystem/Boss/AS_FirstBossBurst', source='/Game/AbilitySystem/Bolts/AS_FireBolt')
for key, value in {'ability_id': 'FirstBoss.Burst', 'min_burst_count': 3, 'max_burst_count': 5,
                   'burst_interval': 0.35, 'windup_seconds': 0.65, 'base_cooldown_seconds': 4.0,
                   'damage': 8.0, 'max_range': 1200.0, 'additional_ignition_probability': 0.0}.items():
    cdo.set_editor_property(key, value)
save(burst)

stomp, cdo = blueprint('/Game/AbilitySystem/Boss/AS_FirstBossFireStomp', unreal.WAbility_FireStomp)
for key, value in {'tile_class': tile.generated_class(), 'cell_size': 200.0, 'lifetime_seconds': 2.5,
                   'damage_interval': 0.5, 'damage': 6.0, 'windup_seconds': 0.95,
                   'base_cooldown_seconds': 6.0, 'center_forward_offset': 250.0,
                   'use_range': 600.0, 'impact_cue': impact}.items():
    cdo.set_editor_property(key, value)
save(stomp)

profile_path = '/Game/AI/FirstBoss/DA_FirstBoss'
profile = unreal.load_asset(profile_path) if unreal.EditorAssetLibrary.does_asset_exist(profile_path) else unreal.EditorAssetLibrary.duplicate_asset(
    '/Game/AI/Prototype/DA_PrototypeMelee', profile_path)
profile.modify()
profile.set_editor_property('attack_ability_ids', ['FirstBoss.Explosion', 'FirstBoss.Burst', 'FirstBoss.FireStomp'])
profile.set_editor_property('move_speed', 190.0)
profile.set_editor_property('sight_radius', 1800.0)
profile.set_editor_property('sight_half_angle', 120.0)
save(profile)

boss, boss_cdo = blueprint('/Game/Actors/AI/FirstBoss/BP_FirstBoss', unreal.WCombatTarget)
boss_cdo.set_editor_property('profile', profile)
boss_cdo.get_component_by_class(unreal.WHealthComponent).set_editor_property('max_health', 320.0)
skills = boss_cdo.get_component_by_class(unreal.WSkillComponent)
skills.set_editor_property('basic_ability_class', None)
skills.set_editor_property('special_ability_class', None)
skills.set_editor_property('additional_ability_classes', [explosion.generated_class(), burst.generated_class(), stomp.generated_class()])
body = boss_cdo.get_editor_property('prototype_body')
body.set_relative_scale3d(unreal.Vector(1.15, 1.15, 1.6))
body.set_material(0, unreal.load_asset('/Game/Actors/WorldObjects/Fire/Prototype/M_TestFire'))
save(boss)

# 저장 후 새 맵을 명시적으로 로드한다. 원본 첫 미션의 시드·배치·지정 적에 쓰지 않는다.
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP if unreal.EditorAssetLibrary.does_asset_exist(MAP) else '/Game/Level/L_Prototype_Mission')
if world.get_name() != 'L_FirstBoss_Validation':
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
keep = (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere, unreal.ExponentialHeightFog, unreal.VolumetricCloud, unreal.WorldSettings)
for actor in ACTORS.get_all_level_actors():
    if not isinstance(actor, keep) and actor.get_class().get_name() != 'LevelScriptActor':
        assert ACTORS.destroy_actor(actor)
world.get_world_settings().set_editor_property('default_game_mode', unreal.load_class(None, '/Game/Mission/Framework/BP_WMissionGameMode.BP_WMissionGameMode_C'))


def spawn(cls, name, xyz):
    actor = ACTORS.spawn_actor_from_class(cls, unreal.Vector(*xyz), unreal.Rotator())
    assert actor
    actor.set_actor_label('BossValidation_' + name)
    actor.set_folder_path('FirstBossValidation')
    return actor


cube = unreal.load_asset('/Engine/BasicShapes/Cube')
for name, xyz, size in [('Ground', (0, 0, -20), (4000, 3000, 40)),
                         ('NorthBoundary', (0, 1450, 80), (4000, 40, 160)),
                         ('SouthBoundary', (0, -1450, 80), (4000, 40, 160)),
                         ('EastBoundary', (1950, 0, 80), (40, 3000, 160)),
                         ('WestBoundary', (-1950, 0, 80), (40, 3000, 160))]:
    part = spawn(unreal.StaticMeshActor, name, xyz)
    part.set_actor_scale3d(unreal.Vector(*(s / 100 for s in size)))
    part.static_mesh_component.set_static_mesh(cube)
    part.static_mesh_component.set_material(0, unreal.load_asset('/Game/Level/Blockout/Materials/M_BO_Earth' if name == 'Ground' else '/Game/Level/Blockout/Materials/M_BO_Plaster'))
    part.static_mesh_component.set_collision_profile_name('BlockAll')
    part.static_mesh_component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)

spawn(unreal.PlayerStart, 'Entry', (-1100, 0, 96))
rescue = spawn(unreal.WRescueTarget, 'Rescue', (-900, 350, 62))
rescue.get_component_by_class(unreal.WMissionObjectiveComponent).set_editor_property('objective_id', 'Boss_RescueCitizen')
enemy = spawn(boss.generated_class(), 'FirstBoss', (650, 0, 96))
objective = enemy.get_component_by_class(unreal.WMissionObjectiveComponent)
objective.set_editor_property('objective_id', 'Boss_FirstBoss')
objective.set_editor_property('prerequisite_objective_ids', ['Boss_RescueCitizen'])
exit_class = unreal.load_class(None, '/Game/Mission/Extraction/BP_TestExtractionPoint.BP_TestExtractionPoint_C')
extraction = spawn(exit_class, 'Extraction', (-1100, 0, 8))
extraction.set_editor_property('extraction_id', 'Boss_EntryExit')
bounds = spawn(unreal.NavMeshBoundsVolume, 'Navigation', (0, 0, 200))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(3900, 2900, 650),
    unreal.Vector(-1100, 0, 92), unreal.Vector(650, 0, 92), 2)
nav = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh))
nav.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
nav.set_editor_property('force_rebuild_on_load', True)
unreal.EditorAssetLibrary.set_metadata_tag(world, 'PrototypePurpose', PURPOSE)
ACTORS.set_selected_level_actors([])
assert unreal.EditorLoadingAndSavingUtils.save_current_level()

table_path = ROOT / 'Content/Mission/Data/DT_MissionDefinition.json'
rows = json.loads(table_path.read_text(encoding='utf-8'))
existing = [r for r in rows if r['Name'] != 'Mission_FirstBossValidation']
rows = existing + [{'Name': 'Mission_FirstBossValidation', 'DisplayName': '첫 보스 전투 [검증 미션]',
    'MissionLevel': MAP + '.L_FirstBoss_Validation', 'SeedLayoutId': 'None',
    'RequiredObjectiveIds': ['Boss_RescueCitizen', 'Boss_FirstBoss'], 'ExtractionPointId': 'Boss_EntryExit',
    'EntrySequence': 'None', 'ReturnSequence': 'None', 'SuccessCurrencyReward': 0}]
table_path.write_text(json.dumps(rows, ensure_ascii=False, indent=4) + '\n', encoding='utf-8')
table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(table_path))
table.get_editor_property('asset_import_data').scripted_add_filename(str(table_path), 0, '')
save(table)

after = {p: hashlib.sha256((ROOT / p).read_bytes()).hexdigest() for p in PRESERVE}
assert BEFORE == after, '기존 맵/첫 미션 콘텐츠 변경 감지'
report = {'engine': unreal.SystemLibrary.get_engine_version(), 'mission': 'Mission_FirstBossValidation',
          'map': MAP, 'required': ['Boss_RescueCitizen', 'Boss_FirstBoss'], 'preserved_sha256': after,
          'boss_abilities': [str(i) for i in profile.get_editor_property('attack_ability_ids')],
          'temporary_visuals': True}
(ROOT / 'Docs/FirstMissionBlockout/FirstBossContentValidation.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_BOSS_CONFIGURED ' + json.dumps(report, ensure_ascii=False))
