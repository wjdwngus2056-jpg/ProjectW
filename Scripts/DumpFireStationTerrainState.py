"""다른 액터를 제외한 Landscape 높이와 현재 저장본의 배치 차이만 읽는다."""
import unreal,json
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
world=unreal.EditorLoadingAndSavingUtils.load_map(layout['map'])
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);actors=list(editor.get_all_level_actors());by_label={a.get_actor_label():a for a in actors}
land=next(a for a in actors if a.get_class().get_name()=='Landscape');ignore=[a for a in actors if a!=land]
samples=[];differences=[]
for name,x,y,z in [('arrival',-1900,-500,0),('work',-650,-800,120),('crew',-500,1350,240),('upper',2100,500,360)]:
    def touches(end_z):return unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,1800),unreal.Vector(x,y,end_z),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True) is not None
    initial=touches(-200);above=touches(800)
    low,high=-200.,800.
    for iteration in range(13):
        mid=(low+high)/2
        if touches(mid):low=mid
        else:high=mid
    samples.append({'name':name,'initial':initial,'above':above,'measured_cm':(low+high)/2,'expected_cm':z})
for i in layout['items']:
    a=by_label[i['label']];p=a.get_actor_location();r=a.get_actor_rotation();s=a.get_actor_scale3d()
    actual={'location':[p.x,p.y,p.z],'rotation':[r.pitch,r.yaw,r.roll],'scale':[s.x,s.y,s.z]}
    if any(abs((a-b+180)%360-180)>.01 if key=='rotation' else abs(a-b)>.01 for key in actual for a,b in zip(actual[key],i[key])):
        differences.append({'label':i['label'],'expected':{key:i[key] for key in actual},'actual':actual})
functions={}
for key,cls in [('mission_panel',unreal.WMissionPanel),('portal',unreal.WPortal),('player_start',unreal.PlayerStart)]:
    found=[a for a in actors if isinstance(a,cls)];assert len(found)==1
    a=found[0];p=a.get_actor_location();r=a.get_actor_rotation()
    functions[key]={'location':[p.x,p.y,p.z],'rotation':[r.pitch,r.yaw,r.roll]}
report={'landscape':land.get_path_name(),'ground_samples':samples,'layout_differences':differences,'functions':functions}
(OUT/'CurrentState.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FIRESTATION_TERRAIN_CURRENT_STATE '+json.dumps(report,ensure_ascii=False))
