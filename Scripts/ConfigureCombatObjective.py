"""테스트용 전투 목표·NPC·장애물·NavMesh 구성. 기존 시민/거점/HUD 배치를 보존한다."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
exec(compile((root / 'Scripts/ConfigureCombatAI.py').read_text(encoding='utf-8'), 'ConfigureCombatAI.py', 'exec'))
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

def agent_blueprint(path, parent, profile_path, melee):
    bp, cdo = blueprint(path, parent)
    bp.modify()
    cdo.set_editor_property('profile', unreal.load_asset(profile_path))
    cdo.set_editor_property('test_follow_player', not melee)
    # NPC도 같은 스킬 구성을 사용할 수 있으나 현재 따라가기 전용 트리는 전투를 요청하지 않는다.
    cdo.get_editor_property('skills').set_editor_property('basic_ability_class', melee_bp.generated_class())
    save(bp)
    return bp.generated_class()

monster_class = agent_blueprint('/Game/Actors/AI/Prototype/BP_PrototypeMeleeThreat', unreal.WCombatTarget,
    '/Game/AI/Prototype/DA_PrototypeMelee', True)
follower_class = agent_blueprint('/Game/Actors/AI/Prototype/BP_PrototypeFollower', unreal.WAICharacter,
    '/Game/AI/Prototype/DA_PrototypeFollower', False)

table = unreal.load_asset('/Game/Mission/Data/DT_MissionDefinition')
assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, str(root / 'Content/Mission/Data/DT_MissionDefinition.json'))
save(table)
unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_Prototype_Mission')

def placed(label, cls, position):
    matches = [a for a in editor.get_all_level_actors() if a.get_actor_label() == label]
    assert len(matches) <= 1, f'사용자 중복 배치는 자동 삭제하지 않음: {label}'
    actor = matches[0] if matches else editor.spawn_actor_from_class(cls, unreal.Vector(*position))
    assert isinstance(actor, cls) if isinstance(cls, type) else actor.get_class() == cls
    actor.set_actor_label(label)
    return actor

floor = placed('TEST_CombatArenaFloor', unreal.StaticMeshActor, (650, 0, -15))
floor.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
floor.set_actor_scale3d(unreal.Vector(24, 18, 0.2))
floor.static_mesh_component.set_collision_profile_name('BlockAll')
wall = placed('TEST_CombatNavigationObstacle', unreal.StaticMeshActor, (650, 0, 125))
wall.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
wall.set_actor_scale3d(unreal.Vector(1, 4, 2.5))
wall.static_mesh_component.set_collision_profile_name('BlockAll')

threats = []
for i, position in enumerate([(1150, 0, 100), (1050, 460, 100), (1050, -460, 100)], 1):
    actor = placed(f'TEST_CombatThreat{i:02}', monster_class, position)
    actor.set_actor_rotation(unreal.Rotator(0, 180, 0), False)
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    objective.set_editor_property('objective_id', f'DefeatThreat{i:02}')
    objective.set_editor_property('prerequisite_objective_ids', ['RescueCitizen'])
    threats.append(actor)
follower = placed('TEST_CompanionFollowOnly', follower_class, (-200, 200, 100))
bounds = placed('TEST_SharedAINavMeshBounds', unreal.NavMeshBoundsVolume, (650, 0, 200))
assert unreal.WAIAssetBuilder.build_prototype_navigation(bounds, unreal.Vector(2500, 1900, 800),
    unreal.Vector(1050, 0, 92), unreal.Vector(300, 0, 92)), '장애물 양쪽 사이 실제 NavMesh 경로 생성 실패'

world = worlds.get_editor_world()
unreal.EditorAssetLibrary.set_metadata_tag(world, 'CombatPrototypePurpose',
    '테스트용: 시민 구조 뒤 지정 근접 적 3체, 공용 AI NPC 따라가기·피아 구분·NavMesh 우회. 정식 모델/UI/동료 합류 규칙 아님.')
assert unreal.EditorLoadingAndSavingUtils.save_current_level()

# 저장 콘텐츠의 구조를 확인한다. 실제 전투/사망/왕복 플레이는 사용자 한 창에서 검증한다.
objective_ids = []
for actor in editor.get_all_level_actors():
    objective = actor.get_component_by_class(unreal.WMissionObjectiveComponent)
    if objective:
        objective_ids.append(str(objective.get_editor_property('objective_id')))
expected = ['RescueCitizen', 'DefeatThreat01', 'DefeatThreat02', 'DefeatThreat03']
assert sorted(objective_ids) == sorted(expected)
assert not follower.get_component_by_class(unreal.WMissionObjectiveComponent)
unreal.log('CombatObjective: saved four unique objectives, common-controller follower and obstacle navigation')
audit = {
    'objective_ids': objective_ids,
    'threats': [a.get_path_name() for a in threats],
    'follower': follower.get_path_name(),
    'navigation_path_built': True,
    'definition': json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table)),
    'temporary_content': True,
    'manual_play': 'pending; open one user play window after final editor build',
}
(root / 'Saved/CombatObjectiveConfiguredAssets.json').write_text(json.dumps(audit, ensure_ascii=False, indent=2), encoding='utf-8')
