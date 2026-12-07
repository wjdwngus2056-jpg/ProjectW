"""저장된 실제 Landscape/콜리전과 주요 평탄 마당 높이를 읽어 확인한다. 게임 입력 없음."""
import unreal,json,runpy
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
runpy.run_path(str(P/'Scripts/InspectFireStationModels.py'),run_name='__main__')
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=list(E.get_all_level_actors());land=next(a for a in actors if a.get_class().get_name()=='Landscape')
meshes=[]
for ident,expected in [('FS_RetainingLow',(300,68,135)),('FS_StairFlight',(600,240,130))]:
    m=unreal.load_asset('/Game/Assets/SobanggunEnvironment/FireStationTerrain/Mesh/SM_Sobanggun_'+ident)
    bounds=m.get_bounding_box();extent=bounds.max-bounds.min
    actual=[extent.x,extent.y,extent.z];assert max(abs(a-b) for a,b in zip(actual,expected))<3,(ident,actual)
    assert m.get_num_triangles(0)>100 and len(m.get_editor_property('static_materials'))==1
    meshes.append({'id':ident,'dimensions_cm':actual,'triangles':m.get_num_triangles(0)})
samples=[]
ignore=[a for a in actors if a!=land]
for name,x,y,z in [('arrival',-1900,-500,0),('work',-650,-800,120),('crew',-500,1350,240),('upper',2100,500,360)]:
    # 5.8에서는 HitResult 세부 속성이 비공개다. 공식 trace 성공/None 반환으로
    # 종료 높이를 이분 탐색하고 다른 액터를 모두 제외해 실제 지형 충돌만 측정한다.
    def touches(end_z):
        return unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,1800),unreal.Vector(x,y,end_z),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True) is not None
    assert touches(-200),name
    low,high=-200.,800.
    for iteration in range(13):
        middle=(low+high)*.5
        if touches(middle):low=middle
        else:high=middle
    actual=(low+high)*.5
    samples.append({'name':name,'hit':True,'impact_cm':[x,y,actual],'actor':land.get_actor_label(),'expected_z_cm':z,'precision_cm':(high-low)/2})
    assert abs(actual-z)<4,(name,samples[-1])
report={'pass':True,'landscape':land.get_path_name(),'floor_removed':True,'meshes':meshes,'ground_samples':samples,'automated_gameplay':False}
(OUT/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('FIRESTATION_LANDSCAPE_SAVED_VERIFIED')
