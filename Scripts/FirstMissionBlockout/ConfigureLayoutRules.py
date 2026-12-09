"""첫 미션 한 구역을 기존 건물·담장·석재로 구성한다. Content/Assets는 읽기만 한다."""
import json
import runpy
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
MAP = '/Game/Level/L_FirstMission_Blockout'
NAV_SIZE = unreal.Vector(8400, 6000, 1000)
DEFINITIONS = json.loads((ROOT / 'Docs/FirstMissionBlockout/ModularBuildingDefinitions.json').read_text(encoding='utf-8'))
E = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

def configure():
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    actors = {a.get_actor_label(): a for a in E.get_all_level_actors()}
    layout = actors['FM_SeedLayout']
    rules = actors.get('FM_LayoutRules') or E.spawn_actor_from_class(unreal.WFirstMissionLayoutRules, unreal.Vector())
    rules.set_actor_label('FM_LayoutRules')
    rules.set_folder_path('FirstMission/20_LayoutRules')
    buildings = []
    data = [
        ('CourtyardHouse', 'FM_Rule_MainHouse', (-546, -496, 0), (502.5, 418.5, 536.5),
         [((0, -496, 0), (0, -256, 72)), ((-546, 216, 0), (-306, 216, 56.16))]),
        ('PorchStore', 'FM_Rule_Store', (-352.5, -352, 0), (352.5, 246.3, 536.5),
         [((150, -352, 0), (150, -112, 72))]),
        ('CompactWarehouse', 'FM_Rule_Warehouse', (-352.5, -209.3, 0), (352.5, 270, 536.5),
         [((-150, 270, 0), (-150, 150, 72))]),
    ]
    for key, label, low, high, entrances in data:
        cls = unreal.load_class(None, '/Game/Mission/FirstMission/Buildings/BP_FM_' + key + '.BP_FM_' + key + '_C')
        assert cls
        actor = actors.get(label) or E.spawn_actor_from_class(cls, unreal.Vector(0, 0, 4000))
        actor.set_actor_label(label)
        actor.set_folder_path('FirstMission/25_RuleBuildings')
        # 기존 문짝을 경첩 기준으로 열어 실제 출입 폭을 확보한다. 메시/화재 부위 수는 바꾸지 않는다.
        for component in actor.get_components_by_class(unreal.StaticMeshComponent):
            name = component.get_name()
            if 'DoorLeft' in name or 'DoorRight' in name:
                rotation = component.get_editor_property('relative_rotation')
                # 재실행에서도 같은 각도를 쓴다. 원본 조립 정의의 닫힌 각도가 기준이다.
                closed = next(p['yaw'] for p in DEFINITIONS[key]['parts'] if p['name'] == name)
                component.set_relative_rotation(unreal.Rotator(pitch=rotation.pitch, yaw=closed + (90 if 'DoorLeft' in name else -90), roll=rotation.roll), False, False)
        b = unreal.WMissionRuleBuilding()
        b.set_editor_property('building', actor)
        b.set_editor_property('footprint', unreal.Box(min=unreal.Vector(*low), max=unreal.Vector(*high)))
        doors = []
        for foot, threshold in entrances:
            d = unreal.WMissionDoorConnection()
            d.set_editor_property('foot', unreal.Vector(*foot))
            d.set_editor_property('threshold', unreal.Vector(*threshold))
            doors.append(d)
        b.set_editor_property('doors', doors)
        buildings.append(b)
    rules.set_editor_property('buildings', buildings)
    subjects = []
    offsets = [
        ('FM_RescueCitizen_Temporary', (0, 0, 62)),
        ('FM_DesignatedThreat01_Temporary', (-300, 300, 96)),
        ('FM_DesignatedThreat02_Temporary', (300, 450, 96)),
        ('FM_DesignatedThreat03_Temporary', (0, 900, 96)),
        ('FM_CourtyardFuel00_Temporary', (-300, -500, 0)),
        ('FM_CourtyardFuel01_Temporary', (350, -300, 0)),
        ('FM_CourtyardFuel02_Temporary', (-300, 450, 0)),
    ]
    for label, offset in offsets:
        s = unreal.WMissionRuleSubject()
        s.set_editor_property('subject', actors[label])
        s.set_editor_property('yard_offset', unreal.Vector(*offset))
        subjects.append(s)
    rules.set_editor_property('subjects', subjects)
    for prop, name, start, end in [
        ('straight', 'StraightWall', (0, 0, 0), (300, 0, 0)),
        ('corner', 'CornerWall', (0, -150, 0), (150, 0, 0)),
    ]:
        m = unreal.WMissionWallModule()
        m.set_editor_property('mesh', unreal.load_asset('/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_' + name))
        m.set_editor_property('start', unreal.Vector(*start))
        m.set_editor_property('end', unreal.Vector(*end))
        rules.set_editor_property(prop, m)
    for prop, path in {
        'gate_column': '/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_RedColumn',
        'gate_beam': '/Game/Assets/SobanggunBuildings/MainHallGateKit/Mesh/SM_Sobanggun_GV_BeamBay',
        'gate_roof': '/Game/Assets/SobanggunBuildings/MainHallGateKit/Mesh/SM_Sobanggun_GT_RoofBay',
        'lane_paving': '/Game/Assets/SobanggunBuildings/MainHallGateKit/Mesh/SM_Sobanggun_GT_PavingBay',
    }.items():
        mesh = unreal.load_asset(path)
        assert mesh, path
        rules.set_editor_property(prop, mesh)
    rules.set_editor_property('decoration_meshes', [unreal.load_asset(
        '/Game/Assets/SobanggunEnvironment/StoneworkKit/Mesh/SM_Sobanggun_ENV_FieldRock' + letter) for letter in ('A', 'B')])
    # 기존 PBR 재질에 공용 그을림 함수를 연결한 복제본을 사용하고 원본은 수정하지 않는다.
    fire_tools = runpy.run_path(str(ROOT / 'Scripts/FirstMissionBlockout/ConfigureModularBuildings.py'), run_name='gate_materials')
    fire_material = fire_tools['fire_material']
    gate_meshes = [rules.get_editor_property(prop) for prop in ('gate_column','gate_beam','gate_roof')]
    rules.set_editor_property('gate_fire_materials', {mesh:fire_material(mesh.get_material(0)) for mesh in gate_meshes})
    rules.set_editor_property('gate_flames', unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop'))
    layout.set_editor_property('rules', rules)
    # 이전 완성 조합은 이 맵에서 사용하지 않는다. 목표 Actor 자체와 정의/스킬 구성은 그대로 둔다.
    layout.set_editor_property('variants', [])
    for label, a in actors.items():
        if label.startswith(('FM_Zone_', 'FM_ZoneAnchor_', 'FM_ShortRouteStone', 'FM_WallCap_')) or label in (
                'FM_FixedFarHouse', 'FM_NorthWall', 'FM_SouthWall', 'FM_EastWall', 'FM_WestWall'):
            assert E.destroy_actor(a)
    ground = actors['FM_Ground']
    ground.set_actor_location(unreal.Vector(900, 500, -20), False, False)
    ground.set_actor_scale3d(unreal.Vector(84, 60, 0.4))
    bounds = actors['FM_NavigationBounds']
    bounds.set_actor_location(unreal.Vector(900, 500, 250), False, False)
    nav = next(a for a in E.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh))
    nav.set_editor_property('runtime_generation', unreal.RuntimeGenerationType.DYNAMIC)
    nav.set_editor_property('force_rebuild_on_load', True)
    # 기존 연소 소품의 임시 큐브 외형만 모델링된 장비대로 교체한다. 상태/내구도/진압 경로는 유지한다.
    rack = unreal.load_asset('/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_EquipmentRack')
    fire_shortcut = actors['FM_FireShortcut_Temporary']
    fire_shortcut.get_editor_property('body').set_static_mesh(rack)
    rack_fire_material = fire_material(rack.get_material(0))
    fire_shortcut.get_editor_property('body').set_material(0, rack_fire_material)
    surface_ref = unreal.ComponentReference()
    surface_ref.set_editor_property('component_property', 'Body')
    fire_shortcut.get_component_by_class(unreal.WFireStateComponent).set_editor_property('surface_component', surface_ref)
    fire_shortcut.set_editor_property('use_modeled_debris', True)
    fire_shortcut.get_editor_property('flame_visual').set_visibility(False)
    fire_shortcut.get_editor_property('ash_visual').set_visibility(False)
    rules.set_editor_property('fire_shortcut', fire_shortcut)
    for label, offset in offsets[4:]:
        body = actors[label].get_editor_property('body')
        body.set_static_mesh(rack)
        body.set_editor_property('relative_location', unreal.Vector())
        body.set_editor_property('relative_scale3d', unreal.Vector(1, 1, 1))
        body.set_material(0, rack_fire_material)
        actors[label].get_component_by_class(unreal.WFireStateComponent).set_editor_property('surface_component', surface_ref)
    # 이전 좌표의 라벨은 게임 화면에 남기지 않는다. 정식 안내는 기존 UMG가 소유한다.
    for label in ('FM_Courtyard', 'FM_Rescue', 'FM_Detour', 'FM_Shortcut', 'FM_TemporaryNotice'):
        actors[label].set_editor_property('is_editor_only_actor', True)
        actors[label].set_actor_hidden_in_game(True)
    assert rules.generate_layout(0)
    assert rules.finish_editor_decoration()
    unreal.WAIAssetBuilder.build_prototype_navigation(bounds, NAV_SIZE,
        actors['FM_Entry'].get_actor_location(), rules.get_editor_property('yard_center'))
    assert rules.validate_navigation()
    # 문루 전체를 저장하지 않는 검토 인스턴스로 읽어 소형 관문과 실제 규모를 비교한다.
    pavilion = unreal.load_class(None, '/Game/Assets/SobanggunBuildings/MainHallGateKit/Blueprint/BP_Sobanggun_GatePavilion.BP_Sobanggun_GatePavilion_C')
    sample = E.spawn_actor_from_class(pavilion, unreal.Vector(0, 0, 8000))
    center, extent = sample.get_actor_bounds(False)
    unreal.log('LAYOUT_PAVILION_SIZE_CM ' + str(extent * 2))
    assert E.destroy_actor(sample)
    E.set_selected_level_actors([rules])
    assert unreal.EditorLoadingAndSavingUtils.save_current_level()
    unreal.log('FIRST_MISSION_LAYOUT_RULES_CONFIGURED')

if __name__ == '__main__':
    configure()
