"""기존 거점 레벨에서 마당의 동선과 시야를 검증하는 목업을 갱신한다."""
import json
import math
import random
from pathlib import Path

import unreal


MAP = '/Game/Level/L_Prototype_FireStation'
BASE_TAG = 'Sobanggun.FireStation.Blockout.V1'
COURTYARD_TAG = 'Sobanggun.FireStation.Courtyard.V3'
FOLDER = 'Blockout_Gwancheong'

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert levels.load_level(MAP), MAP
original = list(editor.get_all_level_actors())


def owned(label):
    matches = [actor for actor in original if actor.get_actor_label() == label]
    if not matches:
        return None
    assert len(matches) == 1 and isinstance(matches[0], unreal.StaticMeshActor), label
    assert any(str(tag) in (BASE_TAG, COURTYARD_TAG) for tag in matches[0].tags), label
    return matches[0]


def single(actor_type):
    matches = [actor for actor in original if isinstance(actor, actor_type)]
    assert len(matches) == 1, actor_type
    return matches[0]


panel = single(unreal.WMissionPanel)
portal = single(unreal.WPortal)
start = single(unreal.PlayerStart)
sun = single(unreal.DirectionalLight)
game_mode = worlds.get_editor_world().get_world_settings().get_editor_property('default_game_mode')
mission = str(panel.get_editor_property('mission_id'))
assert panel and portal.get_editor_property('use_selected_mission') and game_mode
for label in ('BO_Courtyard', 'BO_Gate_Plinth', 'BO_01_MainHall_Step0',
              'BO_02_EquipmentWing_Step0', 'BO_NoticeBoard'):
    assert owned(label), label

root = Path(unreal.Paths.project_dir())
record_dir = root / 'Saved/FireStationBlockout'
backup = record_dir / 'BeforeCourtyardPass' / 'L_Prototype_FireStation.umap'
backup.parent.mkdir(parents=True, exist_ok=True)
if not backup.exists():
    backup.write_bytes((root / 'Content/Level' / backup.name).read_bytes())

cube = unreal.load_asset('/Engine/BasicShapes/Cube')
materials = {name: unreal.load_asset('/Game/Level/Blockout/Materials/M_BO_' + name)
             for name in ('Stone', 'RoofEdge', 'Water', 'Roof')}
assert cube and all(materials.values())
updated = []


def piece(label, position, size, material, folder, yaw=0, pitch=0, walkable=False):
    """치수는 cm 단위다. 디딤터에만 이동 충돌을 둔다."""
    location = unreal.Vector(*position)
    rotation = unreal.Rotator(pitch=pitch, yaw=yaw, roll=0)
    actor = owned(label)
    if actor is None:
        actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, location, rotation)
        assert actor, label
        actor.set_actor_label(label)
        actor.tags = [unreal.Name(COURTYARD_TAG)]
    else:
        assert actor.set_actor_location(location, False, False), label
        actor.set_actor_rotation(rotation, False)
    actor.set_folder_path(FOLDER + '/' + folder)
    actor.set_actor_scale3d(unreal.Vector(*(value / 100 for value in size)))
    component = actor.static_mesh_component
    component.set_static_mesh(cube)
    component.set_material(0, materials[material])
    component.set_collision_profile_name('BlockAll' if walkable else 'NoCollision')
    component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,
                                                unreal.CollisionResponseType.ECR_IGNORE)
    component.set_mobility(unreal.ComponentMobility.STATIC)
    updated.append(actor)


def pave(prefix, points, lane_offsets, stride, width, seed):
    """보행로 방향을 따라 석재의 폭·각도·이음새가 조금씩 달라지도록 배치한다."""
    rng = random.Random(seed)
    index = 0
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        dx, dy = x1 - x0, y1 - y0
        length = math.hypot(dx, dy)
        rows = max(1, round(length / stride))
        angle = math.degrees(math.atan2(dy, dx))
        for row in range(rows):
            t = (row + 0.5) / rows
            for lane in lane_offsets:
                offset = lane + rng.uniform(-7, 7)
                x = x0 + dx * t - dy / length * offset
                y = y0 + dy * t + dx / length * offset
                material = 'RoofEdge' if index % 7 == 3 else 'Stone'
                piece(f'{prefix}{index:02d}', (x, y, 1 + (index % 3) * 0.2),
                      (length / rows * rng.uniform(0.83, 0.96), width + rng.uniform(-10, 10), 3),
                      material, '00_Ground/CourtyardPaths', yaw=angle + rng.uniform(-8, 8))
                index += 1
    return index


# 문루 안쪽 중앙부터 본청 첫 계단까지 이어지는 주 동선이다.
main_count = pave('BO_ApproachStone_',
                  [(-1440, 0), (-1190, 25), (-850, 105), (-490, 135), (-95, 85), (310, -35), (615, 0)],
                  (-70, 70), 122, 132, 31)
# 우물 위쪽의 열린 마당을 돌아 장비동 정면으로 진입한다.
side_count = pave('BO_EquipmentPath_',
                  [(-1030, -6), (-1020, -240), (-945, -435), (-760, -555), (-540, -598),
                   (-350, -685), (-220, -785), (-180, -900)],
                  (0,), 85, 111, 53)
piece('BO_Courtyard_EquipmentApron', (-180, -823, 6), (316, 150, 12),
      'Stone', '00_Ground/CourtyardPaths', walkable=True)

well_labels = [f'BO_WellRim_{index:02d}' for index in range(10)] + ['BO_WellWater']
well_parts = [owned(label) for label in well_labels]
assert all(well_parts)
well_delta = unreal.Vector(-817, -815, 30) - well_parts[-1].get_actor_location()
for actor in well_parts:
    assert actor.set_actor_location(actor.get_actor_location() + well_delta, False, False), actor.get_actor_label()

# 대문 옆 수로는 낮은 단면만 표시하고, 출동 포탈 앞은 보행 공간으로 둔다.
drain = [(-1560, 845), (-1325, 940), (-1125, 1110), (-985, 1320)]
for index, ((x0, y0), (x1, y1)) in enumerate(zip(drain, drain[1:])):
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    x, y = (x0 + x1) / 2, (y0 + y1) / 2
    yaw = math.degrees(math.atan2(dy, dx))
    piece(f'BO_Courtyard_DrainBed_{index}', (x, y, 1), (length + 10, 48, 3),
          'Water', '00_Ground/Drainage', yaw=yaw)
    for sign in (-1, 1):
        offset = sign * 33
        piece(f'BO_Courtyard_DrainEdge_{index}_{sign}', (x - dy / length * offset, y + dx / length * offset, 6),
              (length + 20, 20, 12), 'Stone', '00_Ground/Drainage', yaw=yaw)

# 임무 게시판을 낮은 처마로 구별한다. 상호작용은 기존 패널이 담당한다.
board = owned('BO_NoticeBoard').get_actor_location()
piece('BO_Courtyard_NoticeEave', (board.x - 13, board.y, board.z + 78),
      (90, 265, 10), 'Roof', '08_Functions', pitch=9)
sun.get_component_by_class(unreal.DirectionalLightComponent).set_light_color(unreal.LinearColor(1, 0.94, 0.85, 1), False)

editor.set_selected_level_actors([])
worlds.set_level_viewport_camera_info(unreal.Vector(-2450, -1700, 2800), unreal.Rotator(pitch=-45, yaw=35, roll=0))
assert levels.save_current_level(), MAP

audit = {
    'map': MAP,
    'main_path_stones': main_count,
    'equipment_path_stones': side_count,
    'courtyard_pieces': len(updated),
    'well': [-817, -815, 30],
    'mission': mission,
    'game_mode': game_mode.get_path_name(),
    'player_start': str(start.get_actor_location()),
    'portal': str(portal.get_actor_location()),
    'panel': str(panel.get_actor_location()),
}
(record_dir / 'CourtyardAudit.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log(f'FIRESTATION_COURTYARD_COMPLETE main={main_count} side={side_count} mission={mission}')
