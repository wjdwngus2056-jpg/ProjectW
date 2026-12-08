"""UE 5.8 에디터 작성 도구. 새 맵·표식만 재구성하며 게임 플레이/기존 테스트 맵은 실행·변경하지 않는다."""
import hashlib
import json
import math
from pathlib import Path
import runpy
import unreal

ROOT = Path(unreal.Paths.project_dir())
HERE = ROOT / 'Docs/FirstMissionBlockout'
MAP = '/Game/Level/L_FirstMission_Blockout'
STATION = '/Game/Level/L_Prototype_FireStation'
TAG = 'FirstMissionBlockout'
PURPOSE = '테스트용 임시 블록아웃: 골목·마당, 진압 지름길/우회, 구조·지정 적·입구 탈출. 정식 아트 아님.'
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
WORLDS = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()
CUBE = unreal.load_asset('/Engine/BasicShapes/Cube')
MATS = {name: unreal.load_asset('/Game/Level/Blockout/Materials/M_BO_' + name)
        for name in ['Earth', 'Stone', 'Timber', 'Plaster', 'Tile', 'RoofEdge', 'Paper', 'Teal', 'RedPillar']}
assert all(MATS.values()) and CUBE
test_file = ROOT / 'Content/Level/L_Prototype_Mission.umap'
test_hash = hashlib.sha256(test_file.read_bytes()).hexdigest()
snapshot = {'map': MAP, 'temporary_visuals': True, 'units': 'cm', 'anchors': {}, 'paths': {}}


def save(asset):
    unreal.EditorAssetLibrary.set_metadata_tag(asset, 'PrototypePurpose', PURPOSE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def spawn(cls, name, xyz, folder, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, unreal.Vector(*xyz), unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    assert actor, name
    actor.set_actor_label('FM_' + name)
    actor.set_folder_path('FirstMission/' + folder)
    actor.tags = [unreal.Name(TAG)]
    return actor


def piece(name, xyz, size, mat, folder, yaw=0, pitch=0, solid=True):
    actor = spawn(unreal.StaticMeshActor, name, xyz, folder, yaw)
    actor.set_actor_rotation(unreal.Rotator(pitch=pitch, yaw=yaw, roll=0), False)
    actor.set_actor_scale3d(unreal.Vector(*(v / 100 for v in size)))
    mesh = actor.static_mesh_component
    mesh.set_static_mesh(CUBE)
    mesh.set_material(0, MATS[mat])
    mesh.set_collision_profile_name('BlockAll' if solid else 'NoCollision')
    mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)
    mesh.set_mobility(unreal.ComponentMobility.STATIC)
    return actor


def label(name, text, xyz, size=36, color=(225, 212, 167, 255)):
    actor = spawn(unreal.TextRenderActor, name, xyz, '90_TemporaryLabels', yaw=145)
    component = actor.get_component_by_class(unreal.TextRenderComponent)
    component.set_text(text)
    component.set_world_size(size)
    component.set_text_render_color(unreal.Color(*color))
    component.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    return actor


def house(name, center, size, height=200):
    # 낮은 덩어리·기둥·맞배지붕으로 조선풍 실루엣만 제시한다. 내부 진입을 암시하는 문은 만들지 않는다.
    x, y = center
    sx, sy = size
    folder = '20_Buildings/' + name
    piece(name + '_Mass', (x, y, height / 2), (sx, sy, height), 'Plaster', folder)
    piece(name + '_Base', (x, y, 20), (sx + 20, sy + 20, 40), 'Stone', folder)
    for dx in (-1, 1):
        for dy in (-1, 1):
            piece(name + '_Post_%s_%s' % (dx, dy), (x + dx * (sx / 2 - 14), y + dy * (sy / 2 - 14), height / 2),
                  (24, 24, height + 20), 'Timber', folder)
    rise = 95
    slope = math.degrees(math.atan2(rise, sx / 2 + 30))
    run = math.hypot(sx / 2 + 30, rise)
    for sign in (-1, 1):
        piece(name + '_Roof_' + str(sign), (x + sign * (sx / 4 + 15), y, height + rise / 2 + 18),
              (run, sy + 70, 18), 'Tile', folder, pitch=-sign * slope, solid=False)
    piece(name + '_Ridge', (x, y, height + rise + 26), (30, sy + 80, 26), 'RoofEdge', folder, solid=False)


# 기존 미션은 복제 원본으로만 읽는다. 새 맵 내부에서는 조명·하늘만 남겨 숨은 목표/동료를 배제한다.
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP if unreal.EditorAssetLibrary.does_asset_exist(MAP) else '/Game/Level/L_Prototype_Mission')
assert world
if world.get_name() != 'L_FirstMission_Blockout':
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
    # save_map은 복사본을 저장해도 현재 편집 월드를 전환하지 않으므로 명시적으로 다시 연다.
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
keep_classes = (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
                unreal.ExponentialHeightFog, unreal.VolumetricCloud, unreal.WorldSettings)
for actor in ACTORS.get_all_level_actors():
    if not isinstance(actor, keep_classes) and actor.get_class().get_name() != 'LevelScriptActor':
        assert ACTORS.destroy_actor(actor), actor.get_name()
world = WORLDS.get_editor_world()
mode = unreal.load_class(None, '/Game/Mission/Framework/BP_WMissionGameMode.BP_WMissionGameMode_C')
world.get_world_settings().set_editor_property('default_game_mode', mode)

# 38×24m 보행 공간. 전경 담은 낮추고 건물과 벽은 카메라 충돌을 무시한다.
piece('Ground', (-100, 100, -20), (4200, 3000, 40), 'Earth', '00_Ground')
piece('SouthWall', (-100, -1080, 110), (3860, 60, 220), 'Plaster', '10_Boundary')
piece('NorthWall', (-100, 1280, 55), (3860, 60, 110), 'Plaster', '10_Boundary')
piece('EastWall', (1800, 100, 110), (60, 2420, 220), 'Plaster', '10_Boundary')
piece('WestWall', (-2000, 100, 55), (60, 2420, 110), 'Plaster', '10_Boundary')
for y, z in [(-1080, 230), (1280, 120)]:
    piece('WallCap_' + str(y), (-100, y, z), (3900, 90, 20), 'Tile', '10_Boundary', solid=False)
house('CentralHouse', (-625, 50), (1050, 800), 200)
house('FarHouse', (1250, -890), (750, 250), 190)
house('FarStore', (1430, 1020), (560, 300), 180)

# 마당 중앙의 실제 충돌 모퉁이. 양쪽 여유 폭은 5m 이상으로 적 2체의 길을 읽는다.
piece('CourtyardCorner', (800, 180, 85), (260, 500, 170), 'Plaster', '30_Courtyard')
piece('CornerCap', (800, 180, 177), (290, 530, 20), 'Tile', '30_Courtyard', solid=False)
for i in range(7):
    piece('ShortRouteStone%02d' % i, (-1300 + i * 205, -700, 1), (120, 180, 2), 'Stone', '00_Ground', solid=False)
for i in range(7):
    piece('DetourStone%02d' % i, (-1400 + i * 245, 820, 1), (110, 150, 2), 'Stone', '00_Ground', yaw=25, solid=False)

start = spawn(unreal.PlayerStart, 'Entry', (-1770, -700, 96), '40_Gameplay', yaw=0)
snapshot['anchors']['entry'] = [-1770, -700, 96]
rescue = spawn(unreal.WRescueTarget, 'RescueCitizen_Temporary', (250, -650, 62), '40_Gameplay')
rescue.get_component_by_class(unreal.WMissionObjectiveComponent).set_editor_property('objective_id', 'First_RescueCitizen')
snapshot['anchors']['rescue'] = [250, -650, 62]
extraction = spawn(unreal.load_class(None, '/Game/Mission/Extraction/BP_TestExtractionPoint.BP_TestExtractionPoint_C'),
                   'EntryExtraction_Temporary', (-1770, -700, 8), '40_Gameplay')
extraction.set_editor_property('extraction_id', 'First_EntryExit')
snapshot['anchors']['extraction'] = [-1770, -700, 8]

gate_bp_path = '/Game/Mission/FirstMission/BP_FirstFirePassage'
if unreal.EditorAssetLibrary.does_asset_exist(gate_bp_path):
    gate_bp = unreal.load_asset(gate_bp_path)
else:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.WFirePassage)
    gate_bp = ASSETS.create_asset('BP_FirstFirePassage', '/Game/Mission/FirstMission', unreal.Blueprint, factory)
unreal.BlueprintEditorLibrary.compile_blueprint(gate_bp)
gate_cdo = unreal.get_default_object(gate_bp.generated_class())
gate_cdo.get_editor_property('body').set_material(0, unreal.load_asset('/Game/Actors/Fire/Materials/MI_FireWood'))
gate_cdo.get_editor_property('fire_presentation').set_editor_property('flame_system', unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop'))
gate_cdo.set_editor_property('ash_material', unreal.load_asset('/Game/Actors/WorldObjects/Fire/Prototype/M_TestAsh'))
fire_defaults = gate_cdo.get_editor_property('fire_state')
fire_defaults.set_editor_property('maximum_intensity', 100)
fire_defaults.set_editor_property('maximum_burn_resistance', 900)
save(gate_bp)
gate = spawn(gate_bp.generated_class(), 'FireShortcut_Temporary', (-650, -700, 0), '50_Fire')
snapshot['anchors']['fire_shortcut'] = [-650, -700, 0]

for i, position in enumerate([(1050, -430, 96), (1370, 410, 96), (420, 860, 96)], 1):
    cls = unreal.load_class(None, ('/Game/Actors/AI/Prototype/BP_PrototypeFlameThreat.BP_PrototypeFlameThreat_C'
                                  if i == 2 else '/Game/Actors/AI/Prototype/BP_PrototypeMeleeThreat.BP_PrototypeMeleeThreat_C'))
    threat = spawn(cls, 'DesignatedThreat%02d_Temporary' % i, position, '40_Gameplay', yaw=180)
    objective = threat.get_component_by_class(unreal.WMissionObjectiveComponent)
    objective.set_editor_property('objective_id', 'First_Threat%02d' % i)
    # 이 현장은 구조와 전투 순서를 선택한다. 기존 테스트 미션의 구조 선행 조건은 바꾸지 않는다.
    objective.set_editor_property('prerequisite_objective_ids', [])
    if i == 2:
        threat.set_editor_property('profile', unreal.load_asset('/Game/AI/Prototype/DA_FirstMissionRanged'))
        threat.get_component_by_class(unreal.WSkillComponent).set_editor_property('basic_ability_class',
            unreal.load_class(None, '/Game/AbilitySystem/Bolts/AS_FireBolt.AS_FireBolt_C'))
    snapshot['anchors']['threat%02d' % i] = list(position)

fire_cls = unreal.load_class(None, '/Game/Actors/WorldObjects/Fire/Prototype/BP_TestFireSource.BP_TestFireSource_C')
for i, (position, burning) in enumerate([((1430, -500, 65), True), ((1410, 720, 65), False), ((1120, 740, 65), False)]):
    fire = spawn(fire_cls, 'CourtyardFuel%02d_Temporary' % i, position, '50_Fire')
    state = fire.get_component_by_class(unreal.WFireStateComponent)
    state.set_editor_property('starts_burning', burning)
    state.set_editor_property('maximum_burn_resistance', 900)

# 표식은 레벨의 임시 라벨이다. 기존 UMG HUD·결과 체계와 플레이어 카메라 에셋을 재사용한다.
label('TemporaryNotice', 'TEMP BLOCKOUT', (-1750, -920, 170), 32)
label('Shortcut', 'WATER / SHORT ROUTE', (-1040, -900, 150), 28, (130, 215, 235, 255))
label('Detour', 'DETOUR', (-1400, 580, 120), 30, (225, 212, 167, 255))
label('Rescue', 'SOS', (250, -680, 225), 32, (255, 220, 110, 255))
label('Courtyard', 'COURTYARD', (1180, 80, 25), 32)

bounds = spawn(unreal.NavMeshBoundsVolume, 'NavigationBounds', (-100, 100, 200), '80_Navigation')
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
    unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92)), '진압 전 우회 경로 생성 실패'
nav = next(a for a in ACTORS.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh))
nav.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC_MODIFIERS_ONLY)
nav.set_editor_property('force_rebuild_on_load', True)


def path(name, start_xyz, end_xyz):
    result = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, unreal.Vector(*start_xyz), unreal.Vector(*end_xyz))
    assert result and result.is_valid() and not result.is_partial(), name
    points = [[round(p.x, 1), round(p.y, 1), round(p.z, 1)] for p in result.get_editor_property('path_points')]
    snapshot['paths'][name] = {'length_cm': round(result.get_path_length(), 1), 'points': points}


path('entry_to_rescue_burning', (-1770, -700, 92), (250, -650, 92))
for i in range(1, 4):
    path('threat%02d_to_rescue' % i, snapshot['anchors']['threat%02d' % i], (250, -650, 92))
path('courtyard_corner_diagonal', (500, -250, 92), (1200, 550, 92))
assert max(p[1] for p in snapshot['paths']['entry_to_rescue_burning']['points']) > 450, '불을 통과하는 잘못된 경로'
configure_seeded_placement = runpy.run_path(str(Path(__file__).with_name('ConfigureSeededPlacement.py')))['configure_seeded_placement']
configure_seeded_placement(world)
# 재구성 시에도 저장된 재사용 구역 외형과 원거리 화염 적 설정을 이어간다.
configure_zones = runpy.run_path(str(Path(__file__).with_name('ConfigureZoneComposition.py')))['configure_zone_composition']
configure_zones(world)
configure_buildings = runpy.run_path(str(Path(__file__).with_name('ConfigureModularBuildings.py')))['configure_modular_buildings']
configure_buildings(world)
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
    unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
unreal.EditorAssetLibrary.set_metadata_tag(world, 'PrototypePurpose', PURPOSE)
unreal.EditorAssetLibrary.set_metadata_tag(world, 'MissionId', 'Mission_FirstCourtyard')
ACTORS.set_selected_level_actors([])
WORLDS.set_level_viewport_camera_info(unreal.Vector(-2900, 3100, 3700), unreal.Rotator(pitch=-45, yaw=-35, roll=0))
assert unreal.EditorLoadingAndSavingUtils.save_current_level()

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(ROOT / 'Content/Mission/Data/DT_MissionDefinition.json'))
table.get_editor_property('asset_import_data').scripted_add_filename(str(ROOT / 'Content/Mission/Data/DT_MissionDefinition.json'), 0, '')
save(table)

# 거점의 기존 게시판과 출동 포탈을 공통 미션 선택에 사용한다.
unreal.EditorLoadingAndSavingUtils.load_map(STATION)
station_actors = ACTORS.get_all_level_actors()
panel = next(a for a in station_actors if isinstance(a, unreal.WMissionPanel) and a.get_actor_label() == 'BP_MissionPanel')
portal = next(a for a in station_actors if isinstance(a, unreal.WPortal) and a.get_editor_property('use_selected_mission'))
portal_pos = portal.get_actor_location()
panel_pos = panel.get_actor_location()
snapshot['station_panel'] = [panel_pos.x, panel_pos.y, panel_pos.z]
snapshot['station_portal'] = [portal_pos.x, portal_pos.y, portal_pos.z]
assert hashlib.sha256(test_file.read_bytes()).hexdigest() == test_hash, '기존 테스트 맵 파일 변경 감지'
snapshot['test_mission_sha256'] = test_hash
(HERE / 'LayoutSnapshot.json').write_text(json.dumps(snapshot, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_MISSION_BLOCKOUT_SAVED ' + json.dumps(snapshot, ensure_ascii=False))
