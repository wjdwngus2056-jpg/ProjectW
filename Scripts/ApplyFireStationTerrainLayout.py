"""가져온 실제 Landscape 위에 기존 건물과 기능 액터를 보존하여 재배치한다."""
import unreal,json,hashlib
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'));OWNER=layout['owner_tag']
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=list(editor.get_all_level_actors());by_label={a.get_actor_label():a for a in actors}
lands=[a for a in actors if a.get_class().get_name()=='Landscape'];assert len(lands)==1,'실제 Landscape가 하나 있어야 합니다.'
land=lands[0];components=land.get_components_by_class(unreal.LandscapeComponent);assert len(components)>0
land.set_actor_scale3d(unreal.Vector(*layout['landscape']['scale']))
land.set_actor_location(unreal.Vector(*layout['landscape']['origin']),False,False)
land.set_actor_label(layout['landscape']['label']);land.set_folder_path('Gwancheong/00_Terrain/Landscape')
land.tags=[unreal.Name('Sobanggun.FireStation.Landscape.V1')]
land.set_editor_property('landscape_material',unreal.load_asset(layout['landscape']['material']))
land.set_editor_property('collision_mip_level',0)

def single(cls):
    found=[a for a in actors if isinstance(a,cls)];assert len(found)==1;return found[0]
panel=single(unreal.WMissionPanel);portal=single(unreal.WPortal);start=single(unreal.PlayerStart)
state={'mission_id':str(panel.get_editor_property('mission_id')),'selected':portal.get_editor_property('use_selected_mission'),
       'destination':str(portal.get_editor_property('destination_level')),'panel_distance':panel.get_editor_property('interaction_distance'),
       'portal_distance':portal.get_editor_property('interaction_distance'),'game_mode':world.get_world_settings().get_editor_property('default_game_mode').get_path_name()}
assert state['mission_id']=='Mission_Test' and state['selected']
assets={}
for i in layout['items']:
    if i['asset'] not in assets:
        assets[i['asset']]=unreal.EditorAssetLibrary.load_blueprint_class(i['asset']) if i['kind']=='blueprint' else unreal.load_asset(i['asset'])
        assert assets[i['asset']],i['asset']
root_names={i['label']:by_label[i['label']].get_name() for i in layout['items'] if i['kind']=='blueprint'}
created=[];moved=[]
for i in layout['items']:
    actor=by_label.get(i['label'])
    if actor:assert OWNER in [str(t) for t in actor.tags],i['label']
    else:
        actor=editor.spawn_actor_from_class(assets[i['asset']] if i['kind']=='blueprint' else unreal.StaticMeshActor,unreal.Vector(*i['location']))
        actor.set_actor_label(i['label']);actor.tags=[unreal.Name(OWNER)];created.append(i['label'])
    actor.set_actor_location(unreal.Vector(*i['location']),False,False)
    p,y,r=i['rotation'];actor.set_actor_rotation(unreal.Rotator(pitch=p,yaw=y,roll=r),False)
    actor.set_actor_scale3d(unreal.Vector(*i['scale']));actor.set_folder_path(i['folder'])
    if i['kind']=='mesh':
        c=actor.static_mesh_component;c.set_static_mesh(assets[i['asset']]);c.set_mobility(unreal.ComponentMobility.STATIC)
        c.set_collision_profile_name('BlockAll' if i['solid'] else 'NoCollision')
        c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE)
    moved.append(i['label'])
keep={i['label'] for i in layout['items']};removed=[]
# Landscape 구성과 모든 에셋 참조를 확인한 다음 이 작업 소유의 옛 바닥/배치만 제거한다.
for a in actors:
    if OWNER in [str(t) for t in a.tags] and a.get_actor_label() not in keep:
        removed.append(a.get_actor_label());assert editor.destroy_actor(a)
    elif a.get_name()=='Floor_0':
        m=a.static_mesh_component.get_editor_property('static_mesh');assert m and '/MapTemplates/SM_Template_Map_Floor' in m.get_path_name()
        removed.append(a.get_actor_label());assert editor.destroy_actor(a)
assert 'SG_TemporaryGround' in removed or 'SG_TemporaryGround' not in by_label
for key,a in [('mission_panel',panel),('portal',portal),('player_start',start)]:
    a.set_actor_location(unreal.Vector(*layout['functions'][key]),False,False)
start.set_actor_rotation(unreal.Rotator(pitch=0,yaw=0,roll=0),False)
assert str(panel.get_editor_property('mission_id'))==state['mission_id']
assert portal.get_editor_property('use_selected_mission')==state['selected']
assert str(portal.get_editor_property('destination_level'))==state['destination']
assert panel.get_editor_property('interaction_distance')==state['panel_distance']
assert portal.get_editor_property('interaction_distance')==state['portal_distance']
assert world.get_world_settings().get_editor_property('default_game_mode').get_path_name()==state['game_mode']
for label,name in root_names.items():assert by_label[label].get_name()==name
editor.set_selected_level_actors([])
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(-5300,-5400,4200),unreal.Rotator(pitch=-30,yaw=43,roll=0))
assert unreal.EditorLoadingAndSavingUtils.save_map(world,layout['map'])
report={'pass':True,'actual_landscape':land.get_class().get_path_name(),'components':len(components),'landscape_origin':layout['landscape']['origin'],
    'landscape_scale':layout['landscape']['scale'],'preserved_building_actors':root_names,'gameplay_preserved':state,
    'created':created,'moved':moved,'removed':removed,'vegetation_added':False,'automated_gameplay':False}
(OUT/'PlacementReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FIRESTATION_LANDSCAPE_LAYOUT_SAVED '+str(len(layout['items'])))
