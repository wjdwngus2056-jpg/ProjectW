"""실제 Landscape 높이와 담장 연결·출입부를 확인한다. 게임 조작은 하지 않는다."""
import unreal,json,runpy,math
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001')
runpy.run_path(str(P/'Scripts/InspectFireStationModels.py'),run_name='__main__')
layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=list(E.get_all_level_actors());land=next(a for a in actors if a.get_class().get_name()=='Landscape');ignore=[a for a in actors if a!=land]
samples=[]
for name,x,y,z in [('arrival',-1700,0,0),('work',-600,-900,120),('middle',-600,0,120),('living',-200,1700,240),('crew_back',550,1100,240),('upper',1000,800,360),('main',1900,-750,360)]:
    def hit(end_z):return unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,5000),unreal.Vector(x,y,end_z),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True) is not None
    assert hit(-200),name
    low,high=-200.,2000.
    for _ in range(15):
        middle=(low+high)/2
        if hit(middle):low=middle
        else:high=middle
    actual=(low+high)/2;samples.append({'name':name,'xy':[x,y],'height_cm':actual,'expected_cm':z});assert abs(actual-z)<5,samples[-1]
walls=[a for a in actors if a.get_actor_label().startswith(('SG_Courtyard_Wall_','SG_Courtyard_Corner_'))];ignore=[a for a in actors if a not in walls];joints=[]
for i,(a,b) in enumerate(zip(layout['boundary_nodes_m'],layout['boundary_nodes_m'][1:])):
    dx,dy=b[0]-a[0],b[1]-a[1];length=math.hypot(dx,dy);ux,uy=dx/length,dy/length
    # 각 수평 부재의 가운데와 맞댐, 코너 양팔을 통과하는 보행 폭으로 확인한다.
    distances=[.75,length-.75]
    pieces=[item for item in layout['items'] if item['label'].startswith('SG_Courtyard_Wall_%02d'%i)]
    for item in pieces:
        distances.append((item['location'][0]/100-a[0])*ux+(item['location'][1]/100-a[1])*uy+.1)
    for d in distances:
        x,y=(a[0]+ux*d)*100,(a[1]+uy*d)*100
        if i==3 and -960<x<-640:continue
        z=(a[2]+(b[2]-a[2])*d/length)*100+85
        hit=unreal.SystemLibrary.capsule_trace_single(world,unreal.Vector(x-uy*120,y+ux*120,z),unreal.Vector(x+uy*120,y-ux*120,z),20.,45.,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
        joints.append({'segment':i,'distance_m':d,'blocking':hit is not None});assert hit is not None,joints[-1]
openings=[]
for name,a,b in [('main_gate',(-2150,0,100),(-1850,0,100)),('service_gate',(-800,-2350,220),(-800,-2050,220))]:
    hit=unreal.SystemLibrary.capsule_trace_single(world,unreal.Vector(*a),unreal.Vector(*b),30.,85.,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True)
    openings.append({'name':name,'perimeter_clear':hit is None});assert hit is None,openings[-1]
report={'pass':True,'landscape':land.get_path_name(),'ground_samples':samples,'wall_connection_checks':len(joints),'wall_checks':joints,'openings':openings,'automated_gameplay':False,'vegetation_added':False}
(OUT/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');unreal.log('COURTYARD_SAVED_VERIFIED')
