"""FireStation의 소유 태그가 있는 기본도형 목업을 제작한 모델로 교체한다.

기능 액터와 게임 규칙은 보존하며, 새 모델 생성과 확인이 끝난 뒤 이전 목업을 지운다.
"""
import hashlib
import json
from pathlib import Path
import shutil
import unreal

PROJECT=Path(unreal.Paths.project_dir()).resolve()
LAYOUT=json.loads((PROJECT/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
MAP=LAYOUT['map']; OWNER=LAYOUT['owner_tag']
AUDIT=PROJECT/'Saved/FireStationModelPlacement'
AUDIT.mkdir(parents=True,exist_ok=True)
world=unreal.EditorLoadingAndSavingUtils.load_map(MAP)
assert world
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors=list(editor.get_all_level_actors())

def single(cls):
    found=[a for a in actors if isinstance(a,cls)]
    assert len(found)==1,(cls,len(found))
    return found[0]
panel=single(unreal.WMissionPanel); portal=single(unreal.WPortal); start=single(unreal.PlayerStart)
settings=world.get_world_settings(); game_mode=settings.get_editor_property('default_game_mode')
mission_id=panel.get_editor_property('mission_id')
portal_selected=portal.get_editor_property('use_selected_mission')
destination=portal.get_editor_property('destination_level')
panel_distance=panel.get_editor_property('interaction_distance')
portal_distance=portal.get_editor_property('interaction_distance')
assert str(mission_id)!='None' and portal_selected and game_mode

# 모든 참조를 먼저 해석해 없는 모델 때문에 기존 목업만 없어지는 상황을 막는다.
assets={}
for item in LAYOUT['items']:
    path=item['asset']
    if path not in assets:
        assets[path]=unreal.EditorAssetLibrary.load_blueprint_class(path) if item['kind']=='blueprint' else unreal.load_asset(path)
        assert assets[path],path
        if item['kind']=='mesh': assert isinstance(assets[path],unreal.StaticMesh),path

source=PROJECT/'Content/Level/L_Prototype_FireStation.umap'
backup=AUDIT/'BeforeModelPlacement'/source.name
backup.parent.mkdir(parents=True,exist_ok=True)
if not backup.exists(): shutil.copy2(source,backup)
backup_sha=hashlib.sha256(backup.read_bytes()).hexdigest()

def tags(actor): return {str(t) for t in actor.tags}
to_remove=[]
for actor in actors:
    owned_old=bool(tags(actor)&set(LAYOUT['replaced_tags']))
    if owned_old:
        assert isinstance(actor,unreal.StaticMeshActor) and actor.get_actor_label().startswith('BO_'),actor.get_path_name()
        to_remove.append(actor)
    elif OWNER in tags(actor):
        to_remove.append(actor)
    elif actor.get_name()=='Floor_0':
        assert isinstance(actor,unreal.StaticMeshActor)
        mesh=actor.static_mesh_component.get_editor_property('static_mesh')
        assert mesh and mesh.get_path_name().startswith('/Engine/MapTemplates/SM_Template_Map_Floor.'),str(mesh)
        to_remove.append(actor)
assert all(a not in (panel,portal,start) for a in to_remove)
removed_labels=[a.get_actor_label() for a in to_remove]
preserve={a.get_name():a.get_class().get_path_name() for a in actors if a not in to_remove}

created=[]
with unreal.ScopedEditorTransaction('관청 목업을 제작 모델로 교체'):
    for item in LAYOUT['items']:
        pitch,yaw,roll=item['rotation']
        cls=assets[item['asset']] if item['kind']=='blueprint' else unreal.StaticMeshActor
        actor=editor.spawn_actor_from_class(cls,unreal.Vector(*item['location']),unreal.Rotator(pitch=pitch,yaw=yaw,roll=roll))
        assert actor,item['label']
        actor.set_actor_label(item['label'])
        actor.set_folder_path(item['folder'])
        actor.tags=[unreal.Name(OWNER)]
        actor.set_actor_scale3d(unreal.Vector(*item['scale']))
        if item['kind']=='mesh':
            component=actor.static_mesh_component
            component.set_static_mesh(assets[item['asset']])
            component.set_mobility(unreal.ComponentMobility.STATIC)
            component.set_collision_profile_name('BlockAll' if item['solid'] else 'NoCollision')
            component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE)
        created.append(actor)
    assert len(created)==len(LAYOUT['items'])

    # 모델이 모두 생성된 후 이 작업이 식별한 이전 목업만 삭제한다.
    for actor in to_remove: assert editor.destroy_actor(actor),actor.get_actor_label()

    for key,actor in [('mission_panel',panel),('portal',portal),('player_start',start)]:
        actor.set_actor_location(unreal.Vector(*LAYOUT['functions'][key]),False,False)
        actor.set_folder_path('Gwancheong/08_Functions')

    # 표시용 기본 메시를 계속 숨기고, 상호작용을 찾는 쿼리 영역이 남아 있는지 확인한다.
    interaction_fixes=[]
    for actor in (panel,portal):
        for c in actor.get_components_by_class(unreal.StaticMeshComponent):
            c.set_visibility(False,True); c.set_hidden_in_game(True)
        primitives=actor.get_components_by_class(unreal.PrimitiveComponent)
        query=[c for c in primitives if c.get_collision_enabled() in (unreal.CollisionEnabled.QUERY_ONLY,unreal.CollisionEnabled.QUERY_AND_PHYSICS)]
        if not query:
            # 기존 포탈의 숨긴 표시 구체가 유일한 영역일 때만 통행을 막지 않는 탐색용 쿼리로 되살린다.
            choices=actor.get_components_by_class(unreal.StaticMeshComponent)
            assert choices,actor.get_actor_label()
            c=choices[0]
            c.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
            c.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_DYNAMIC)
            c.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
            c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN,unreal.CollisionResponseType.ECR_OVERLAP)
            interaction_fixes.append(actor.get_name()+':'+c.get_name())

    assert panel.get_editor_property('mission_id')==mission_id
    assert panel.get_editor_property('interaction_distance')==panel_distance
    assert portal.get_editor_property('interaction_distance')==portal_distance
    assert portal.get_editor_property('use_selected_mission')==portal_selected
    assert portal.get_editor_property('destination_level')==destination
    assert settings.get_editor_property('default_game_mode')==game_mode
    remaining=list(editor.get_all_level_actors())
    assert all(not (tags(a)&set(LAYOUT['replaced_tags'])) for a in remaining)
    for name,cls in preserve.items():
        assert any(a.get_name()==name and a.get_class().get_path_name()==cls for a in remaining),(name,'보존 액터 누락')
    # 눈에 보이는 엔진 기본도형이 새 레벨에 남아 있지 않아야 한다.
    visible_basics=[]
    for a in remaining:
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m=c.get_editor_property('static_mesh')
            if m and m.get_path_name().startswith('/Engine/BasicShapes/') and c.get_editor_property('visible') and not c.get_editor_property('hidden_in_game'):
                visible_basics.append(a.get_actor_label()+':'+c.get_name())
    assert not visible_basics,visible_basics

    editor.set_selected_level_actors([])
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(
        unreal.Vector(-3300,-3100,2900),unreal.Rotator(pitch=-32,yaw=42,roll=0))
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,MAP),MAP

report={'pass':True,'map':MAP,'before_actors':len(actors),'removed_count':len(to_remove),'created_count':len(created),
    'after_actors':len(remaining),'removed_labels':removed_labels,'backup':str(backup),'backup_sha256':backup_sha,
    'game_mode':game_mode.get_path_name(),'mission_id':str(mission_id),'portal_selected_mission':portal_selected,
    'portal_location':LAYOUT['functions']['portal'],'interaction_query_repairs':interaction_fixes,
    'visible_basic_shapes':visible_basics,'created':[{'label':a.get_actor_label(),'name':a.get_name()} for a in created],
    'terrain_stage':LAYOUT['terrain_stage']}
(AUDIT/'PlacementReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FIRESTATION_MODEL_PLACEMENT_COMPLETE '+json.dumps({k:v for k,v in report.items() if k not in ('removed_labels','created')},ensure_ascii=False))
