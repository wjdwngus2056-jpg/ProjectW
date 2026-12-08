"""실제 모듈 건물의 저장 참조·PBR/그을림·부위별 화재와 세 시드 구역 경로를 검사한다."""
import json
from pathlib import Path
import runpy
import unreal

ROOT = Path(unreal.Paths.project_dir())
LIB = unreal.EditorAssetLibrary
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
by_label = {a.get_actor_label(): a for a in editor.get_all_level_actors()}
report = {'gameplay_executed': False, 'manual_play': 'pending', 'buildings': {}}

for label, key in [('FM_Zone_Alley', 'CourtyardHouse'), ('FM_Zone_Detour', 'PorchStore'),
                   ('FM_FixedFarHouse', 'CompactWarehouse')]:
    wrapper = by_label[label]
    assert not wrapper.get_components_by_class(unreal.WFireStateComponent), label
    children = list(wrapper.get_all_child_actors(include_descendants=True))
    assert len(children) == 1, (label, len(children))
    building = children[0]
    path = '/Game/Mission/FirstMission/Buildings/BP_FM_' + key
    assert building.get_class().get_path_name().split('.')[0] == path
    bp = unreal.load_asset(path)
    meshes = list(building.get_components_by_class(unreal.StaticMeshComponent))
    states = list(building.get_components_by_class(unreal.WFireStateComponent))
    presentations = list(building.get_components_by_class(unreal.WFirePresentationComponent))
    assert len(meshes) == int(LIB.get_metadata_tag(bp, 'BuildingMeshCount'))
    assert len(states) == len(presentations) == int(LIB.get_metadata_tag(bp, 'BuildingFireCount'))
    assert all(m.get_editor_property('mobility') == unreal.ComponentMobility.MOVABLE for m in meshes)
    bound = {}
    for state in states:
        name = str(state.get_editor_property('surface_component').get_editor_property('component_property'))
        surface = building.get_editor_property(name)
        assert surface in meshes and name not in bound
        assert surface.get_collision_response_to_channel(unreal.CollisionChannel.cast(15)) == unreal.CollisionResponseType.ECR_BLOCK
        source = surface.get_editor_property('static_mesh').get_material(0)
        material = surface.get_material(0)
        assert material.get_editor_property('parent').get_path_name().startswith('/Game/Mission/FirstMission/Materials/Modular/M_FM_ModularFire')
        for role in ('BaseColorTexture', 'RoughnessTexture', 'NormalTexture', 'MetallicTexture'):
            assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(source, role) == unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(material, role)
        bound[name] = state
    for mesh in meshes:
        module = mesh.get_editor_property('static_mesh').get_name().removeprefix('SM_Sobanggun_')
        assert mesh.get_editor_property('static_mesh').get_path_name().startswith('/Game/Assets/SobanggunBuildings/SideWingKit/Mesh/')
        if module.startswith('SW_Wall') or module in ('SW_FoundationBay', 'SW_StairFlight'):
            assert mesh not in [building.get_editor_property(n) for n in bound]
        if module in ('SW_RoofBay', 'SW_GableEnd', 'SW_CeilingBay'):
            assert mesh.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN) == unreal.CollisionResponseType.ECR_IGNORE
            assert mesh.get_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA) == unreal.CollisionResponseType.ECR_IGNORE
            assert not mesh.get_editor_property('can_ever_affect_navigation')
    resolved = []
    for presentation in presentations:
        prop = str(presentation.get_editor_property('state_component').get_editor_property('component_property'))
        state = building.get_editor_property(prop)
        assert state in states and state not in resolved
        resolved.append(state)
    # 새로 배치해도 인스턴스 오버라이드 없이 같은 정의와 재질이 재사용되는지 확인한다.
    fresh = editor.spawn_actor_from_class(building.get_class(), unreal.Vector(0, 0, 8000))
    assert len(fresh.get_components_by_class(unreal.WFireStateComponent)) == len(states)
    assert len(fresh.get_components_by_class(unreal.StaticMeshComponent)) == len(meshes)
    assert editor.destroy_actor(fresh)
    center, extent = building.get_actor_bounds(False)
    report['buildings'][key] = {'blueprint': path, 'wrapper': label, 'meshes': len(meshes), 'fire_surfaces': len(states),
        'initial_fires': sum(s.get_editor_property('starts_burning') for s in states),
        'world_bounds_center': [center.x, center.y, center.z], 'world_bounds_extent': [extent.x, extent.y, extent.z]}
assert sum(b['initial_fires'] for b in report['buildings'].values()) == 1
# 하위 건물의 실제 충돌까지 등록한 최신 NavMesh에서 경로를 다시 검사한다.
runpy.run_path(str(ROOT / 'Scripts/FirstMissionBlockout/InspectZoneComposition.py'))
report['zone_routes'] = json.loads((ROOT / 'Docs/FirstMissionBlockout/ZoneCompositionReview.json').read_text(encoding='utf-8'))
report['pass'] = True
(ROOT / 'Docs/FirstMissionBlockout/ModularBuildingsReview.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
unreal.log('FIRST_MISSION_MODULAR_BUILDINGS_REVIEW_PASS ' + json.dumps(report['buildings'], ensure_ascii=False))

