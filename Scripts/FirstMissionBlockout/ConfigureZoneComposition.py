"""첫 미션 구역을 작성한다. 저장된 BP 외형을 재사용하며 목표/적 Actor와 ID를 교체하지 않는다."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
MAP = '/Game/Level/L_FirstMission_Blockout'
ZONE_DIR = '/Game/Mission/FirstMission/Zones'
# 작은 현장에 검증 가능한 세 조합만 둔다. 값은 정식 난이도/플레이 시간 사양이 아닌 블록아웃 조정값이다.
COMPOSITIONS = {
    'Courtyard': [(0, 0, 0), (0, 0, 0), (0, 0, 0)],
    'NorthLane': [(-180, 0, 0), (0, -300, 90), (0, -100, 0)],
    'SouthLane': [(180, 0, 0), (0, 300, 90), (0, 80, 0)],
}


def configure_zone_composition(world):
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    by_label = {a.get_actor_label(): a for a in editor.get_all_level_actors()}
    layout = by_label['FM_SeedLayout']
    groups = [
        ('Alley', [a for name, a in by_label.items() if name.startswith('FM_CentralHouse_')]),
        ('Courtyard', [by_label[n] for n in ('FM_CourtyardCorner', 'FM_CornerCap') if n in by_label]),
        ('Detour', [a for name, a in by_label.items()
                    if name.startswith('FM_FarStore_') or name.startswith('FM_DetourStone')]),
    ]
    zones, bases = [], []
    existing_variants = [v.copy() for v in layout.get_editor_property('variants')]
    baseline = next(v for v in existing_variants if str(v.get_editor_property('variant_id')) == 'Courtyard')
    previous = {m.get_editor_property('subject').get_actor_label(): m.get_editor_property('anchor')
                for m in baseline.get_editor_property('zone_moves')}
    for name, pieces in groups:
        label = 'FM_Zone_' + name
        path = ZONE_DIR + '/BP_Zone_' + name
        if label in by_label:
            zone = by_label[label]
            anchor = previous.get(label) or by_label['FM_ZoneAnchor_Courtyard_' + name]
            base_pos, base_rot = anchor.get_actor_location(), anchor.get_actor_rotation()
        else:
            assert len(pieces) >= 2, (name, len(pieces))
            # Harvest가 정한 피벗과 무관하게 전체 원본 경계를 맞춰 원래 지형을 정확히 보존한다.
            bounds = [a.get_actor_bounds(False) for a in pieces]
            mins = [min(getattr(c, axis) - getattr(e, axis) for c, e in bounds) for axis in ('x', 'y', 'z')]
            maxs = [max(getattr(c, axis) + getattr(e, axis) for c, e in bounds) for axis in ('x', 'y', 'z')]
            center = unreal.Vector(*((low + high) / 2 for low, high in zip(mins, maxs)))
            bp = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else unreal.WMissionZoneBuilder.harvest_zone(path, pieces)
            assert bp, path
            unreal.EditorAssetLibrary.set_metadata_tag(bp, 'PrototypePurpose',
                '테스트용 임시 구역: Blueprint 뷰포트에서 메시/충돌을 편집. 목표와 전투 상태는 기존 Actor 소유.')
            assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
            zone = editor.spawn_actor_from_class(bp.generated_class(), unreal.Vector())
            assert zone
            saved_root = unreal.EditorAssetLibrary.get_metadata_tag(bp, 'ZoneRootLocation')
            if saved_root:
                # 조립 모델은 원래 구역 피벗을 유지한다. 외형 경계 중심으로 다시 맞추면 지면 높이가 바뀐다.
                zone.set_actor_location(unreal.Vector(*json.loads(saved_root)), False, False)
            else:
                current, _ = zone.get_actor_bounds(False)
                zone.set_actor_location(center - current, False, False)
            zone.set_actor_label(label)
            zone.set_folder_path('FirstMission/25_ReusableZones')
            zone.tags = [unreal.Name('FirstMissionBlockout'), unreal.Name('MissionZone')]
            base_pos, base_rot = zone.get_actor_location(), zone.get_actor_rotation()
            for piece in pieces:
                assert editor.destroy_actor(piece)
        assert zone.get_editor_property('root_component').get_editor_property('mobility') == unreal.ComponentMobility.MOVABLE
        assert all(c.get_editor_property('mobility') == unreal.ComponentMobility.MOVABLE
                   for c in zone.get_components_by_class(unreal.StaticMeshComponent))
        zones.append(zone)
        bases.append((base_pos, base_rot))
    updated_variants = []
    for variant in existing_variants:
        variant_id = str(variant.get_editor_property('variant_id'))
        moves = []
        for zone, (base_pos, base_rot), (dx, dy, yaw) in zip(zones, bases, COMPOSITIONS[variant_id], strict=True):
            label = 'FM_ZoneAnchor_' + variant_id + '_' + zone.get_actor_label().removeprefix('FM_Zone_')
            anchor = by_label.get(label)
            pos = base_pos + unreal.Vector(dx, dy, 0)
            rot = unreal.Rotator(pitch=base_rot.pitch, yaw=base_rot.yaw + yaw, roll=base_rot.roll)
            if not anchor:
                anchor = editor.spawn_actor_from_class(unreal.TargetPoint, pos, rot)
            anchor.set_actor_location(pos, False, False)
            anchor.set_actor_rotation(rot, False)
            anchor.set_actor_label(label)
            anchor.set_folder_path('FirstMission/45_SeedPlacement/' + variant_id + '/Zones')
            anchor.tags = [unreal.Name('FirstMissionZoneAnchor')]
            move = unreal.WMissionPlacementMove()
            move.set_editor_property('subject', zone)
            move.set_editor_property('anchor', anchor)
            moves.append(move)
        variant.set_editor_property('zone_moves', moves)
        updated_variants.append(variant)
    layout.set_editor_property('variants', updated_variants)
    nav = next(a for a in editor.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh))
    nav.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
    nav.set_editor_property('force_rebuild_on_load', True)
    editor.set_selected_level_actors([])
    unreal.log('FIRST_MISSION_ZONES_CONFIGURED ' + json.dumps(list(COMPOSITIONS)))


if __name__ == '__main__':
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    assert world
    configure_zone_composition(world)
    # 저장본은 기본 조합으로만 빌드한다. 모든 조합의 경로 검사는 별도 읽기 전용 검토 월드에서 한다.
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    bounds = next(a for a in editor.get_all_level_actors() if isinstance(a, unreal.NavMeshBoundsVolume))
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()



