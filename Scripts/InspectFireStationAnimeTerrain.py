"""저장된 평탄 마당과 단차 석축을 읽어 확인한다. 자동 게임 조작은 없다."""
import unreal,json,runpy,math
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')
runpy.run_path(str(P/'Scripts/InspectFireStationModels.py'),run_name='__main__')
layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'));E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();actors=list(E.get_all_level_actors());land=next(a for a in actors if a.get_class().get_name()=='Landscape')
ignore=[a for a in actors if a!=land];samples=[]
for name,x,y,z in [('entry',-1700,0,0),('work',-600,-900,120),('living',-200,1700,240),('crew_back',550,1100,240),('main',1900,-750,360),('outside',-2500,-1200,0),('rear',3500,0,0)]:
    def hit(end_z):return unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,5000),unreal.Vector(x,y,end_z),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True) is not None
    assert hit(-200);low,high=-200.,2000.
    for _ in range(15):
        mid=(low+high)/2
        if hit(mid):low=mid
        else:high=mid
    actual=(low+high)/2;assert abs(actual-z)<3,(name,actual,z);samples.append({'name':name,'height_cm':actual,'expected_cm':z})
stone=[a for a in actors if a.get_actor_label().startswith('SG_Anime_Terrace_')];ignore=[a for a in actors if a not in stone];checks=[]
for edge in layout['retaining_edges']:
    p,q=edge['p_m'],edge['q_m'];dx,dy=q[0]-p[0],q[1]-p[1];length=math.hypot(dx,dy);ux,uy=dx/length,dy/length
    for t in (.08,.5,.92):
        x=(p[0]+dx*t)*100;y=(p[1]+dy*t)*100;z=(edge['low_m']+.55)*100
        hit=unreal.SystemLibrary.capsule_trace_single(world,unreal.Vector(x-uy*110,y+ux*110,z),unreal.Vector(x+uy*110,y-ux*110,z),15.,30.,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
        assert hit is not None,(edge['label'],t);checks.append({'edge':edge['label'],'fraction':t,'stone_blocks':True})
original=json.loads((OUT/'before/FireStationModelLayout.json').read_text(encoding='utf-8'))
for label in ('SG_MainHall','SG_EquipmentWing','SG_CrewWing','SG_GatePavilion'):
    old=next(i for i in original['items'] if i['label']==label);new=next(i for i in layout['items'] if i['label']==label);assert old['location']==new['location'] and old['rotation']==new['rotation']
assert original['functions']==layout['functions']
pavers=[a for a in actors if a.get_actor_label().startswith('SG_Courtyard_Paver_')];assert len(pavers)>0
for actor in pavers:
    c=actor.static_mesh_component;mesh=c.get_editor_property('static_mesh');assert '/AnimeTerracesV001/' in mesh.get_path_name();assert c.get_material(0)==mesh.get_material(0)
report={'pass':True,'ground_samples':samples,'retaining_faces':checks,'terrace_edges':len(layout['retaining_edges']),'pavers':len(pavers),'building_transforms_preserved':True,'functional_settings_preserved':True,'automated_gameplay':False}
(OUT/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');unreal.log('ANIME_TERRACES_SAVED_VERIFIED')
