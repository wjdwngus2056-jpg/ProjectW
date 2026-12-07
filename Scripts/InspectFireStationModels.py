"""저장된 거점의 모델 교체·기능 액터 보존과 배치 명세를 확인한다."""
import json
from pathlib import Path
import unreal
PROJECT=Path(unreal.Paths.project_dir()).resolve()
LAYOUT=json.loads((PROJECT/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
world=unreal.EditorLoadingAndSavingUtils.load_map(LAYOUT['map']); assert world
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors=list(editor.get_all_level_actors()); by_label={a.get_actor_label():a for a in actors}
owned=[a for a in actors if LAYOUT['owner_tag'] in [str(t) for t in a.tags]]
assert len(owned)==len(LAYOUT['items'])
counts={}; results=[]
for item in LAYOUT['items']:
    actor=by_label[item['label']]
    loc=actor.get_actor_location(); rot=actor.get_actor_rotation(); scale=actor.get_actor_scale3d()
    assert max(abs(a-b) for a,b in zip([loc.x,loc.y,loc.z],item['location']))<.01,item['label']
    assert max(abs(a-b) for a,b in zip([scale.x,scale.y,scale.z],item['scale']))<.0001,item['label']
    for a,b in zip([rot.pitch,rot.yaw,rot.roll],item['rotation']): assert abs((a-b+180)%360-180)<.01,(item['label'],str(rot),item['rotation'])
    meshes=actor.get_components_by_class(unreal.StaticMeshComponent)
    if item['kind']=='blueprint':
        expected=110 if item['label']=='SG_MainHall' else 63 if item['label']=='SG_GatePavilion' else 60
        assert len(meshes)==expected,(item['label'],len(meshes))
        counts[item['label']]=len(meshes)
    else:
        assert len(meshes)==1 and meshes[0].get_editor_property('static_mesh')==unreal.load_asset(item['asset']),item['label']
    results.append({'label':item['label'],'pass':True,'mesh_components':len(meshes)})
for a in actors:
    assert not ({str(t) for t in a.tags}&set(LAYOUT['replaced_tags'])),a.get_actor_label()
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        m=c.get_editor_property('static_mesh')
        assert not (m and m.get_path_name().startswith('/Engine/BasicShapes/') and c.get_editor_property('visible') and not c.get_editor_property('hidden_in_game')),a.get_actor_label()
def one(cls):
    found=[a for a in actors if isinstance(a,cls)]; assert len(found)==1,cls
    return found[0]
panel=one(unreal.WMissionPanel); portal=one(unreal.WPortal); start=one(unreal.PlayerStart)
assert str(panel.get_editor_property('mission_id'))=='Mission_Test'
assert portal.get_editor_property('use_selected_mission')
assert world.get_world_settings().get_editor_property('default_game_mode').get_path_name()=='/Game/FireStation/Framework/BP_WFireStationGameMode.BP_WFireStationGameMode_C'
for actor in (panel,portal):
    assert any(c.get_collision_enabled() in (unreal.CollisionEnabled.QUERY_ONLY,unreal.CollisionEnabled.QUERY_AND_PHYSICS)
               for c in actor.get_components_by_class(unreal.PrimitiveComponent)),actor.get_actor_label()
for key,actor in [('mission_panel',panel),('portal',portal),('player_start',start)]:
    p=actor.get_actor_location()
    assert max(abs(a-b) for a,b in zip([p.x,p.y,p.z],LAYOUT['functions'][key]))<.01,key
# 모델 정면 +Y가 배치 명세의 각 마당 방향을 향하는지 확인한다.
fronts=LAYOUT.get('building_front_vectors',{'SG_MainHall':[-1,0],'SG_EquipmentWing':[0,1],'SG_CrewWing':[0,-1],'SG_GatePavilion':[-1,0]})
for label,expected in fronts.items():
    normal=unreal.MathLibrary.get_right_vector(by_label[label].get_actor_rotation())
    assert normal.x*expected[0]+normal.y*expected[1]>.99,label
landscape_report=None
if LAYOUT.get('landscape'):
    landscapes=[a for a in actors if a.get_class().get_name()=='Landscape']
    assert len(landscapes)==1
    land=landscapes[0]; spec=LAYOUT['landscape']
    assert land.get_actor_label()==spec['label']
    for actual,expected in [(land.get_actor_location(),spec['origin']),(land.get_actor_scale3d(),spec['scale'])]:
        assert max(abs(a-b) for a,b in zip([actual.x,actual.y,actual.z],expected))<.001
    components=land.get_components_by_class(unreal.LandscapeComponent)
    collisions=land.get_components_by_class(unreal.LandscapeHeightfieldCollisionComponent)
    assert len(components)==len(collisions)>0
    assert land.get_editor_property('landscape_material')==unreal.load_asset(spec['material'])
    assert not any(a.get_actor_label()=='SG_TemporaryGround' or a.get_name()=='Floor_0' for a in actors)
    assert not any(c.get_editor_property('static_mesh') and 'FS_GroundProxy' in c.get_editor_property('static_mesh').get_path_name() for a in actors for c in a.get_components_by_class(unreal.StaticMeshComponent))
    landscape_report={'class':land.get_class().get_path_name(),'components':len(components),'collision_components':len(collisions),'floor_mesh_actors':0}
out=PROJECT/'Saved/FireStationModelPlacement'
report={'pass':True,'map':LAYOUT['map'],'persistent_actor_count':len(actors),'placed_actors':len(owned),
        'building_components':counts,'visible_basic_shapes':0,'old_blockout_actors':0,
        'mission_id':str(panel.get_editor_property('mission_id')),'selected_mission_portal':True,'function_query_shapes_preserved':True,
        'landscape':landscape_report,
        'scope':'저장본 재로드 및 배치/충돌 설정 확인. 자동 플레이 테스트 없음.','actors':results}
(out/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FIRESTATION_MODEL_LAYOUT_VERIFIED '+str(len(owned))+' models; '+str(len(actors))+' actors')
