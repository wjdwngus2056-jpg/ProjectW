"""첫 미션의 에디터 배치 후보를 작성한다. 기존 미션과 거점 맵은 건드리지 않는다."""
import json
import runpy
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
MAP = '/Game/Level/L_FirstMission_Blockout'
TAG = unreal.Name('FirstMissionSeedPlacement')
SUBJECTS = ['RescueCitizen_Temporary',
            'DesignatedThreat01_Temporary', 'DesignatedThreat02_Temporary', 'DesignatedThreat03_Temporary',
            'CourtyardFuel00_Temporary', 'CourtyardFuel01_Temporary', 'CourtyardFuel02_Temporary']
VARIANTS = {
    'Courtyard': [(250, -650), (1050, -430), (1370, 410), (420, 860),
                  (1430, -500), (1410, 720), (1120, 740)],
    'NorthLane': [(180, 790), (520, -495), (1080, 630), (1520, 290),
                  (430, 400), (1370, -495), (1550, 605)],
    'SouthLane': [(1450, -470), (490, -700), (1460, 380), (370, 870),
                  (900, -475), (490, 510), (1450, 695)],
}


def configure_seeded_placement(world):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    existing = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors() if TAG not in actor.tags}
    for actor in actors.get_all_level_actors():
        if TAG in actor.tags:
            assert actors.destroy_actor(actor)

    def spawn(cls, label, location, rotation, folder):
        actor = actors.spawn_actor_from_class(cls, location, rotation)
        assert actor, label
        actor.set_actor_label(label)
        actor.set_folder_path(folder)
        actor.tags = [TAG]
        return actor

    entry = existing['FM_Entry']
    layout = spawn(unreal.WMissionSeedLayout, 'FM_SeedLayout', entry.get_actor_location(), unreal.Rotator(),
                   'FirstMission/45_SeedPlacement')
    layout.set_editor_property('layout_id', 'FirstCourtyard')
    layout.set_editor_property('entry', entry)

    subjects = [existing['FM_' + name] for name in SUBJECTS]
    for subject in subjects:
        root = subject.get_editor_property('root_component')
        if root.get_editor_property('mobility') != unreal.ComponentMobility.MOVABLE:
            root.set_mobility(unreal.ComponentMobility.MOVABLE)

    rescue_label = existing['FM_Rescue']
    rescue_label.get_editor_property('root_component').set_mobility(unreal.ComponentMobility.MOVABLE)
    keep_world = unreal.AttachmentRule.KEEP_WORLD
    rescue_label.attach_to_actor(subjects[0], unreal.Name('None'), keep_world, keep_world, keep_world, False)
    assert rescue_label.get_attach_parent_actor() == subjects[0]

    # 통로가 닫힌 저장 NavMesh에서 후보마다 진입점부터 온전한 경로가 있는지 확인한다.
    results = {}
    variants = []
    for variant_id, positions in VARIANTS.items():
        variant = unreal.WMissionPlacementVariant()
        variant.set_editor_property('variant_id', variant_id)
        moves = []
        checked_paths = {}
        for subject, name, (x, y) in zip(subjects, SUBJECTS, positions, strict=True):
            location = unreal.Vector(x, y, subject.get_actor_location().z)
            anchor = spawn(unreal.TargetPoint, 'FM_%s_%s' % (variant_id, name), location,
                           subject.get_actor_rotation(), 'FirstMission/45_SeedPlacement/' + variant_id)
            path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, entry.get_actor_location(), location)
            assert path and path.is_valid() and not path.is_partial(), (variant_id, name)
            last = path.get_editor_property('path_points')[-1]
            assert (last.x - x) ** 2 + (last.y - y) ** 2 <= 45 ** 2, (variant_id, name, last)
            checked_paths[name] = round(path.get_path_length(), 1)

            move = unreal.WMissionPlacementMove()
            move.set_editor_property('subject', subject)
            move.set_editor_property('anchor', anchor)
            moves.append(move)
        variant.set_editor_property('moves', moves)
        variants.append(variant)
        results[variant_id] = checked_paths
    layout.set_editor_property('variants', variants)
    actors.set_selected_level_actors([])
    unreal.log('FIRST_MISSION_SEED_PATHS ' + json.dumps(results, ensure_ascii=False))


if __name__ == '__main__':
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    assert world
    bounds = next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
                  if isinstance(a, unreal.NavMeshBoundsVolume))
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(500, -250, 92), unreal.Vector(1200, 550, 92)), '저장 맵의 후보 검사에 사용할 경로 생성 실패'
    configure_seeded_placement(world)
    configure_zones = runpy.run_path(str(Path(__file__).with_name('ConfigureZoneComposition.py')))['configure_zone_composition']
    configure_zones(world)
    assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(4200, 2800, 650),
        unreal.Vector(-1770, -700, 92), unreal.Vector(250, -650, 92))
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()

    table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
    source = str(ROOT / 'Content/Mission/Data/DT_MissionDefinition.json')
    assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, source)
    table.get_editor_property('asset_import_data').scripted_add_filename(source, 0, '')
    assert unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
