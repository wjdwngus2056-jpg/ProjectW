"""테스트용 공용 AI·스킬 에셋 구성. HUD/기존 기본공격 설정을 보존한다."""
import unreal

assets = unreal.AssetToolsHelpers.get_asset_tools()

def asset(path, cls, factory):
    existing = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if existing:
        assert isinstance(existing, cls), path
        return existing
    folder, name = path.rsplit('/', 1)
    return assets.create_asset(name, folder, cls, factory)

def data_asset(path, cls):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    return asset(path, cls, factory)

def blueprint(path, parent):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent)
    bp = asset(path, unreal.Blueprint, factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp, unreal.get_default_object(bp.generated_class())

def save(obj):
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)

board = asset('/Game/AI/Prototype/BB_PrototypeAgent', unreal.BlackboardData, unreal.BlackboardDataFactory())
for role, actions, team, hostiles in [
    ('Melee', [unreal.WAIAction.ENGAGE_HOSTILE, unreal.WAIAction.IDLE], 2, [1]),
    ('Follower', [unreal.WAIAction.FOLLOW_LEADER, unreal.WAIAction.IDLE], 1, [2]),
]:
    tree = asset(f'/Game/AI/Prototype/BT_Prototype{role}', unreal.BehaviorTree, unreal.BehaviorTreeFactory())
    assert unreal.WAIAssetBuilder.build_prototype_tree(tree, board, actions)
    profile = data_asset(f'/Game/AI/Prototype/DA_Prototype{role}', unreal.WAIAgentProfile)
    profile.set_editor_property('behavior_tree', tree)
    profile.set_editor_property('team_id', team)
    profile.set_editor_property('hostile_team_ids', hostiles)
    save(tree)
    save(profile)
save(board)

melee_bp, _ = blueprint('/Game/AbilitySystem/Prototype/AS_PrototypeMelee', unreal.WAbility_Melee)
area_bp, _ = blueprint('/Game/AbilitySystem/Prototype/AS_PrototypeAreaPulse', unreal.WAbility_AreaPulse)
save(melee_bp)
save(area_bp)

player_bp = unreal.load_asset('/Game/Actors/Character/BP_PlayerCharacter')
player_bp.modify()
player = unreal.get_default_object(player_bp.generated_class())
skills = player.get_editor_property('skill_component')
skills.set_editor_property('special_ability_class', area_bp.generated_class())
save(player_bp)

action_path = '/Game/Input/InputAction/IA_W_SpecialAttack'
action = unreal.load_asset(action_path) if unreal.EditorAssetLibrary.does_asset_exist(action_path) else unreal.EditorAssetLibrary.duplicate_asset('/Game/Input/InputAction/IA_W_BasicAttack', action_path)
assert isinstance(action, unreal.InputAction)
context = unreal.load_asset('/Game/Input/IMC_MainIMC')
context.modify()
context.unmap_all_keys_from_action(action)
key = unreal.Key()
key.set_editor_property('key_name', 'RightMouseButton')
context.map_key(action, key)
save(action)
save(context)
controller_bp = unreal.load_asset('/Game/Core/Framework/PlayerController/BP_WPlayerController')
controller_bp.modify()
unreal.get_default_object(controller_bp.generated_class()).set_editor_property('special_attack_action', action)
save(controller_bp)

unreal.log('CombatAI: saved shared Blackboard, role trees/profiles, common skills and right-click input')
