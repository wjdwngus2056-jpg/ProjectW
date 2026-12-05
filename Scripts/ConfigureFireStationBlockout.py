"""FireStation에 조선풍 관청 그레이박스를 배치한다. 게임 규칙과 BP 기본값은 변경하지 않는다.

UE 5.8 에디터 Python 또는 PythonScript commandlet에서 실행한다.
이 스크립트가 소유한 태그의 목업만 갱신하므로 수동으로 추가한 액터는 보존한다.
"""
import json
import math
from pathlib import Path
import unreal


MAP = '/Game/Level/L_Prototype_FireStation'
TAG = 'Sobanggun.FireStation.Blockout.V1'
FOLDER = 'Blockout_Gwancheong'
MATERIAL_DIR = '/Game/Level/Blockout/Materials'
root = Path(unreal.Paths.project_dir())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert levels.load_level(MAP), 'FireStation 레벨을 열 수 없습니다.'
world = worlds.get_editor_world()
original_mode = world.get_world_settings().get_editor_property('default_game_mode')
original_actors = list(editor.get_all_level_actors())
panels = [a for a in original_actors if isinstance(a, unreal.WMissionPanel)]
portals = [a for a in original_actors if isinstance(a, unreal.WPortal)]
starts = [a for a in original_actors if isinstance(a, unreal.PlayerStart)]
assert len(panels) == len(portals) == len(starts) == 1, '기존 기능 액터의 수를 먼저 확인하세요.'
panel, portal, start = panels[0], portals[0], starts[0]
mission_id = str(panel.get_editor_property('mission_id'))
selected_mission = portal.get_editor_property('use_selected_mission')
assert selected_mission, '기존 출동 포탈은 선택 미션 출동 모드여야 합니다.'

# 배치 생성 전 기존 레벨의 사본을 Saved에 한 번만 보관한다.
backup = root / 'Saved/FireStationBlockout/Before'
backup.mkdir(parents=True, exist_ok=True)
source_map = root / 'Content/Level/L_Prototype_FireStation.umap'
backup_map = backup / source_map.name
if not backup_map.exists():
    backup_map.write_bytes(source_map.read_bytes())
authority_backup = root / 'Saved/FireStationBlockout/BeforeAuthorityPass'
authority_backup.mkdir(parents=True, exist_ok=True)
if not (authority_backup / source_map.name).exists():
    (authority_backup / source_map.name).write_bytes(source_map.read_bytes())

for actor in original_actors:
    if TAG in [str(t) for t in actor.tags]:
        assert editor.destroy_actor(actor)

assets = unreal.AssetToolsHelpers.get_asset_tools()
materials = {}
palette = {
    'Earth': (0.40, 0.30, 0.19), 'Plaster': (0.72, 0.66, 0.52),
    'Timber': (0.22, 0.115, 0.055), 'Roof': (0.105, 0.145, 0.18),
    'Stone': (0.34, 0.36, 0.35), 'Teal': (0.035, 0.25, 0.24),
    'Paper': (0.86, 0.80, 0.63), 'Water': (0.06, 0.31, 0.36),
    'Reserve': (0.24, 0.33, 0.27),
    'RedPillar': (0.28, 0.035, 0.022), 'JadeTrim': (0.025, 0.16, 0.105),
    'Tile': (0.035, 0.05, 0.065), 'RoofEdge': (0.58, 0.57, 0.50),
}
for name, color in palette.items():
    path = MATERIAL_DIR + '/M_BO_' + name
    material = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if material is None:
        material = assets.create_asset('M_BO_' + name, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
        rgb = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
        rgb.set_editor_property('constant', unreal.LinearColor(*color, 1.0))
        unreal.MaterialEditingLibrary.connect_material_property(rgb, '', unreal.MaterialProperty.MP_BASE_COLOR)
        roughness = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant)
        roughness.set_editor_property('r', 0.88)
        unreal.MaterialEditingLibrary.connect_material_property(roughness, '', unreal.MaterialProperty.MP_ROUGHNESS)
        unreal.MaterialEditingLibrary.recompile_material(material)
        unreal.EditorAssetLibrary.set_metadata_tag(material, 'Purpose', '관청 목업용 단색. 정식 모델링 단계에서 교체한다.')
        assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    materials[name] = material

cube = unreal.load_asset('/Engine/BasicShapes/Cube')
cylinder = unreal.load_asset('/Engine/BasicShapes/Cylinder')
assert cube and cylinder
created = []


def piece(name, position, size, material, folder, rotation=(0, 0, 0), solid=True, mesh=None):
    """치수는 cm. 지붕·표식은 충돌 없이, 이동 경계는 카메라 채널만 무시한다."""
    # Python Rotator의 위치 인자 순서는 C++과 다르므로 축 이름을 명시한다.
    orientation = unreal.Rotator(pitch=rotation[0], yaw=rotation[1], roll=rotation[2])
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*position), orientation)
    assert actor
    actor.set_actor_label('BO_' + name)
    actor.set_folder_path(FOLDER + '/' + folder)
    actor.tags = [unreal.Name(TAG)]
    component = actor.static_mesh_component
    component.set_static_mesh(mesh or cube)
    actor.set_actor_scale3d(unreal.Vector(*(v / 100.0 for v in size)))
    component.set_material(0, materials[material])
    component.set_collision_profile_name('BlockAll' if solid else 'NoCollision')
    component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)
    component.set_mobility(unreal.ComponentMobility.STATIC)
    created.append(actor)
    return actor


def roof_mass(local, width, depth, eave, rise):
    """두 경사면과 짧은 들린 처마로 기와지붕의 실루엣만 표현한다."""
    run = depth / 2 + 70
    slope = math.degrees(math.atan2(rise, run))
    span = math.hypot(run, rise)
    lip_run, lift = 100, 25
    for sign in (-1, 1):
        local('Roof' + str(sign), sign * run / 2, 0, eave + rise / 2,
              span + 10, width + 190, 28, 'Tile', pitch=-sign * slope, solid=False)
        local('Eave' + str(sign), sign * (run + lip_run / 2), 0, eave + lift / 2,
              math.hypot(lip_run, lift) + 8, width + 230, 24, 'Tile',
              pitch=sign * math.degrees(math.atan2(lift, lip_run)), solid=False)
        local('EaveEdge' + str(sign), sign * (run + lip_run), 0, eave + lift + 2,
              18, width + 240, 20, 'RoofEdge', solid=False)
    local('Ridge', 0, 0, eave + rise + 18, 38, width + 250, 34, 'RoofEdge', solid=False)


def building(name, center, width, depth, yaw=0):
    """출입구와 계단이 있는 건물을 바닥·벽·기둥·맞배지붕 부품으로 구성한다."""
    # 로컬 X의 음수 쪽이 정면이다. 양옆 건물은 마당을 바라보게 회전한다.
    folder = name
    cx, cy = center
    angle = math.radians(yaw)

    def local(label, x, y, z, sx, sy, sz, material, pitch=0, solid=True):
        px = cx + x * math.cos(angle) - y * math.sin(angle)
        py = cy + x * math.sin(angle) + y * math.cos(angle)
        return piece(name + '_' + label, (px, py, z), (sx, sy, sz), material, folder,
                     (pitch, yaw, 0), solid)

    main = name == '01_MainHall'
    base, body = (180, 400) if main else (80, 290)
    local('Foundation', 0, 0, base / 2, depth, width, base, 'Stone')
    local('FoundationCap', 0, 0, base - 8, depth + 28, width + 28, 16, 'RoofEdge')
    local('Floor', 0, 0, base + 4, depth - 20, width - 20, 8, 'Timber')
    local('RearWall', depth / 2 - 10, 0, base + body / 2, 20, width, body, 'Plaster')
    for sign in (-1, 1):
        local('SideWall' + str(sign), 45, sign * (width / 2 - 10), base + body / 2, depth - 90, 20, body, 'Plaster')
        opening = 400 if main else 240
        segment = (width - opening) / 2
        local('FrontWall' + str(sign), -depth / 2 + 150, sign * (opening / 2 + segment / 2),
              base + body / 2, 20, segment, body, 'Plaster')
        local('Window' + str(sign), -depth / 2 + 137, sign * (opening / 2 + segment / 2),
              base + body * 0.58, 6, min(260, segment - 50), body * 0.5, 'Paper', solid=False)
        for x in (-depth / 2 + 30, depth / 2 - 30):
            local('Post_%s_%s' % (sign, x), x, sign * (width / 2 - 40), base + body / 2 + 10,
                  30, 30, body + 20, 'RedPillar')
    for y in (-width / 6, width / 6):
        local('PorchPost' + str(y), -depth / 2 + 30, y, base + body / 2 + 10,
              30, 30, body + 20, 'RedPillar')
    local('FrontBeam', -depth / 2 + 30, 0, base + body + 26, 38, width + 35, 34, 'JadeTrim', solid=False)
    for index, y in enumerate((-width / 2 + 40, -width / 6, width / 6, width / 2 - 40)):
        local('ColumnFoot' + str(index), -depth / 2 + 30, y, base + 22, 48, 48, 44, 'RoofEdge')
        local('Bracket' + str(index), -depth / 2 + 25, y, base + body + 15, 110, 75, 35, 'JadeTrim', solid=False)
    if main:
        local('Plaque', -depth / 2 + 7, 0, base + body - 10, 14, 300, 70, 'Timber', solid=False)
    # 20cm 계단은 현재 이동 컴포넌트의 최대 보행 단차 45cm보다 낮게 둔다.
    steps, run = (9, 45) if main else (3, 40)
    for step in range(steps):
        height = 20 * (step + 1)
        local('Step' + str(step), -depth / 2 - steps * run + run / 2 + step * run, 0, height / 2,
              run, 700 if main else 320, height, 'Stone')
    roof_mass(local, width, depth, base + body + 70, 240 if main else 145)


# 약 38×34m의 대지 중앙은 이동과 기능 사이 동선을 위해 비워 둔다.
piece('Courtyard', (100, 0, -12), (4000, 3500, 24), 'Earth', '00_Ground')
for index in range(12):
    piece('ApproachStone_%02d' % index, (-1450 + index * 190, 0, 2),
          (130, 180, 4), 'Stone', '00_Ground', solid=False)

building('01_MainHall', (1430, 0), 1900, 820)
# 정면은 로컬 -X이므로 음수 Y 쪽 건물은 -90도, 양수 Y 쪽은 +90도로 둔다.
building('02_EquipmentWing', (-180, -1280), 1350, 520, -90)
building('03_CrewWing', (-180, 1280), 1350, 520, 90)

# 돌 기단·회벽·담장 덮개의 세 층으로 대지 경계를 나타낸다.
def wall(name, x, y, sx, sy):
    piece(name + '_Base', (x, y, 35), (sx, sy, 70), 'Stone', '04_Walls')
    piece(name + '_Plaster', (x, y, 125), (sx, sy, 110), 'Plaster', '04_Walls')
    piece(name + '_Cap', (x, y, 187), (sx + 16, sy + 16, 16), 'Roof', '04_Walls', solid=False)


wall('RearWall', 1980, 0, 40, 3400)
wall('WestWall', 100, -1680, 3800, 40)
wall('EastWall', 100, 1680, 3800, 40)
for sign in (-1, 1):
    wall('FrontWall' + str(sign), -1780, sign * 1140, 40, 1080)


def gate_local(label, x, y, z, sx, sy, sz, material, pitch=0, solid=True):
    return piece('Gate_' + label, (-1660 + x, y, z), (sx, sy, sz), material, '05_Gate',
                 (pitch, 0, 0), solid)


# 통로를 세 칸으로 나눈 2층 문루. 상부는 조형 목업이며 중앙 본청보다 낮게 둔다.
gate_local('Plinth', 0, 0, 20, 440, 1160, 40, 'Stone')
gate_local('Step', -240, 0, 10, 40, 1040, 20, 'Stone')
for row, x in enumerate((-150, 150)):
    for bay, y in enumerate((-480, -160, 160, 480)):
        gate_local('Pier_%s_%s' % (row, bay), x, y, 115, 52, 52, 150, 'RoofEdge')
        gate_local('LowerPost_%s_%s' % (row, bay), x, y, 295, 36, 36, 210, 'RedPillar')
        gate_local('UpperPost_%s_%s' % (row, bay), x, y, 540, 28, 28, 200, 'RedPillar')
        gate_local('UpperBracket_%s_%s' % (row, bay), x, y, 650, 100, 70, 30, 'JadeTrim', solid=False)
    gate_local('LowerBeam' + str(row), x, 0, 405, 45, 1050, 38, 'JadeTrim', solid=False)
    gate_local('Rail' + str(row), x + (-65 if row == 0 else 65), 0, 525, 24, 1080, 20, 'RedPillar', solid=False)
    for bay in range(11):
        gate_local('RailPanel_%s_%s' % (row, bay), x + (-65 if row == 0 else 65), -500 + bay * 100,
                   480, 14, 68, 65, 'JadeTrim', solid=False)
gate_local('UpperDeck', 0, 0, 420, 470, 1120, 40, 'Timber')
gate_local('Plaque', -220, 0, 615, 12, 260, 65, 'Timber', solid=False)
roof_mass(gate_local, 1100, 420, 680, 120)
# 북과 깃발은 사용자가 준 참고의 형태만 간단한 도형으로 표시한다.
piece('Gate_Drum', (-1660, 310, 545), (140, 140, 36), 'Paper', '05_Gate', (90, 0, 0), solid=False, mesh=cylinder)
piece('Gate_DrumCenter', (-1680, 310, 545), (30, 30, 38), 'RedPillar', '05_Gate', (90, 0, 0), solid=False, mesh=cylinder)
for sign in (-1, 1):
    gate_local('FlagPole' + str(sign), -220, sign * 465, 560, 12, 12, 240, 'Timber', solid=False)
    gate_local('Flag' + str(sign), -220, sign * 465, 580, 8, 80, 150, 'RedPillar', solid=False)

# 우물은 통로 바깥에 둔 조형 목업이며 보충 기능은 구현하지 않는다.
for index in range(10):
    a = math.tau * index / 10
    piece('WellRim_%02d' % index, (-1050 + 95 * math.cos(a), -1010 + 95 * math.sin(a), 50),
          (50, 42, 100), 'Stone', '06_Well', (0, math.degrees(a), 0))
piece('WellWater', (-1050, -1010, 30), (140, 140, 8), 'Water', '06_Well', solid=False, mesh=cylinder)

# 동쪽 여백은 향후 시설용이다. 낮은 바닥 색으로 공간만 표시한다.
piece('ExpansionPad', (1440, 1270, 2), (650, 550, 4), 'Reserve', '07_Expansion', solid=False)

# 기존 상호작용 액터를 이동하며 MissionId·출동 설정·맵 참조를 보존한다.
panel.set_actor_location(unreal.Vector(850, -570, 95), False, False)
panel.set_folder_path(FOLDER + '/08_Functions')
portal.set_actor_location(unreal.Vector(-1400, 380, 90), False, False)
portal.set_folder_path(FOLDER + '/08_Functions')
start.set_actor_location(unreal.Vector(-150, 0, 94), False, False)
start.set_actor_rotation(unreal.Rotator(0, 0, 0), False)
start.set_folder_path(FOLDER + '/08_Functions')
for actor in (panel, portal):
    for component in actor.get_components_by_class(unreal.StaticMeshComponent):
        component.set_visibility(False, True)
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

# 실제 패널 위치에 게시판을, 출동 액터 위치에는 바닥 색과 깃발을 둔다.
for sign in (-1, 1):
    piece('NoticePost' + str(sign), (850, -570 + sign * 100, 105), (18, 18, 210), 'Timber', '08_Functions')
piece('NoticeBoard', (850, -570, 155), (20, 230, 125), 'Timber', '08_Functions')
piece('NoticePaper', (838, -570, 155), (3, 175, 90), 'Paper', '08_Functions', solid=False)
piece('DispatchPad', (-1400, 380, 3), (240, 240, 6), 'Teal', '08_Functions', solid=False)
for sign in (-1, 1):
    piece('DispatchPost' + str(sign), (-1400, 380 + sign * 135, 110), (18, 18, 220), 'Timber', '08_Functions')
    piece('DispatchBanner' + str(sign), (-1400, 380 + sign * 135, 165), (8, 65, 85), 'Teal', '08_Functions', solid=False)

# 기존 바닥은 외곽 낙하 방지용으로 낮춰 유지한다. 새 마당의 윗면은 Z=0이다.
old_floor = next(a for a in original_actors if a.get_name() == 'Floor_0')
old_floor.set_actor_location(unreal.Vector(0, 0, -35), False, False)
old_floor.set_folder_path(FOLDER + '/00_Ground')
old_floor.static_mesh_component.set_material(0, materials['Earth'])

assert str(panel.get_editor_property('mission_id')) == mission_id
assert portal.get_editor_property('use_selected_mission') == selected_mission
assert world.get_world_settings().get_editor_property('default_game_mode') == original_mode
by_label = {actor.get_actor_label(): actor for actor in created}
for name, toward_y in [('02_EquipmentWing', 1), ('03_CrewWing', -1)]:
    center = by_label['BO_' + name + '_Foundation'].get_actor_location()
    front = by_label['BO_' + name + '_FrontBeam'].get_actor_location()
    assert (front.y - center.y) * toward_y > 0, '양옆 건물은 마당을 향해야 합니다.'
main_top = by_label['BO_01_MainHall_Ridge'].get_actor_bounds(False)[0].z
assert main_top > by_label['BO_Gate_Ridge'].get_actor_bounds(False)[0].z
editor.set_selected_level_actors([])
worlds.set_level_viewport_camera_info(unreal.Vector(-3300, -3400, 3600), unreal.Rotator(pitch=-37, yaw=45, roll=0))
assert levels.save_current_level()

audit = {
    'map': MAP, 'generated_actor_count': len(created), 'site_cm': [3800, 3400],
    'mission_id': mission_id, 'selected_mission_portal': selected_mission,
    'game_mode': original_mode.get_path_name(),
    'player_start': [-150, 0, 94], 'mission_panel': [850, -570, 95], 'dispatch': [-1400, 380, 90],
    'version': 'v002', 'main_hall_platform_cm': 180, 'main_hall_roof_peak_cm': 925,
    'gate_roof_peak_cm': 835, 'wing_roof_peak_cm': 620,
    'notes': ['관청 그레이박스 v2. 정식 건축·복식·문양 아트가 아님.',
              '지붕 충돌 없음, 벽·바닥의 카메라 채널 무시. 현재 캐릭터·카메라 기본값 유지.',
              '수동 플레이 결과는 사용자가 확인한다.'],
    'actors': [{'label': a.get_actor_label(), 'folder': str(a.get_folder_path())} for a in created],
}
(root / 'Saved/FireStationBlockout/BuildAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('FIRESTATION_BLOCKOUT_COMPLETE actors=%d' % len(created))
