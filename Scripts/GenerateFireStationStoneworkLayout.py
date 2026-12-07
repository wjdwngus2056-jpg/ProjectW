"""기존 건물과 통로를 유지하고 석축 마감/자연석의 배치 명세만 만든다."""
import json,math,random
from pathlib import Path
P=Path(__file__).resolve().parent.parent
OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
base=json.loads((OUT/'before/Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
ROOT='/Game/Assets/SobanggunEnvironment/StoneworkKit/Mesh/SM_Sobanggun_'
items=[];replacements={}
def add(label,ident,pos,yaw=0,scale=(1,1,1),ground=False,rotation=None):
    item={'label':label,'asset':ROOT+ident,'location':list(pos),'rotation':rotation or [0,yaw,0],'scale':list(scale),'folder':'Gwancheong/00_Terrain/'+('NaturalStone' if ground else 'StoneworkFinish'),'kind':'mesh','solid':True}
    if ground:item['snap_to_landscape']=True;item['embed_cm']=max(15,28*scale[2])
    items.append(item)
for i,item in enumerate(base['items']):
    if 'FS_RetainingLow' not in item['asset']:continue
    replacements[item['label']]=ROOT+('ENV_RetainingA' if i%2 else 'ENV_RetainingB')
    label=item['label']
    if label.startswith('SG_UpperRetaining') and not ('_S_1_' in label or '_N_1_' in label):continue
    pos=list(item['location']);pos[2]+=119
    add('SG_Stonework_Cap_'+label[3:],'ENV_Coping',pos,item['rotation'][1],item['scale'])
for label,x,y,z in [('UpperSouthLow',1530,-1443,120),('UpperSouthHigh',1530,-1443,240),('UpperNorthLow',1530,1157,120),('UpperNorthHigh',1530,1157,240),('EntrySouth',-1360,-1243,0),('EntryNorth',-1360,1057,0),('CrewWest',-1043,1040,120),('CrewEast',957,1040,120)]:
    add('SG_Stonework_End_'+label,'ENV_RetainingEnd',(x,y,z),90 if not label.startswith('Crew') else 0)
stairs=[('Arrival',(-1600,-350,0),90),('MainLower',(1050,0,120),90),('MainUpper',(1290,0,240),90),('Crew',(0,800,120),180)]
for label,(x,y,z),yaw in stairs:
    angle=math.radians(yaw)
    for side in (-1,1):
        add('SG_Stonework_Cheek_%s_%s'%(label,'L' if side<0 else 'R'),'ENV_StairCheek',(x+side*335*math.cos(angle),y+side*335*math.sin(angle),z),yaw)
for label,pos,yaw in [('EntryFoot',(-1720,-350,1),90),('EntryTop',(-1360,-350,121),90),('MainFoot',(930,0,121),90),('MainTop',(1530,0,361),90),('CrewFoot',(0,680,121),180),('CrewTop',(0,1040,241),180)]:
    add('SG_Stonework_Landing_'+label,'ENV_Landing',pos,yaw)

buildings=[(18,32,-9,9),(-13,-2,-22,-15),(-7,4,16,26),(-26,-21,-9,2)]
route=[(-53,-7),(-35,-7),(-26,-9),(-24,-17),(-21,-29),(5,-30),(20,-23),(30,-15),(29,-8)]
def distance_to_segment(x,y,p,q):
    dx,dy=q[0]-p[0],q[1]-p[1];t=max(0,min(1,((x-p[0])*dx+(y-p[1])*dy)/(dx*dx+dy*dy)))
    return math.hypot(x-p[0]-t*dx,y-p[1]-t*dy)
def allowed(x,y,r):
    for a,b,c,d in buildings:
        if a-r<x<b+r and c-r<y<d+r:return False
    if -28-r<x<10+r and -6.8-r<y<.1+r:return False
    if 9.2-r<x<17+r and -3.8-r<y<3.8+r:return False
    if -3.8-r<x<3.8+r and 6.5-r<y<17+r:return False
    if any(math.hypot(x-a,y-b)<r+2.3 for a,b in [(-9,-8),(0,-3),(-20,5)]):return False
    if min(distance_to_segment(x,y,a,b) for a,b in zip(route,route[1:]))<r+2.1:return False
    return True
rng=random.Random(417)
clusters=[(-32,-15),(-32,11),(-40,9),(-27,13),(-19,15),(-17,-20),(-12,-26),(9,-23),(16,-17),(24,-18),(34,-12),(39,-5),(40,8),(30,17),(19,17),(10,29),(-6,29),(-13,23),(-12,13),(6,-10)]
idents=['ENV_BoulderA','ENV_BoulderB','ENV_BoulderC','ENV_FieldRockA','ENV_FieldRockB']
radius={'ENV_BoulderA':1.3,'ENV_BoulderB':1.7,'ENV_BoulderC':1.05,'ENV_FieldRockA':.575,'ENV_FieldRockB':.6}
for ci,(cx,cy) in enumerate(clusters):
    for j in range(4):
        ident=idents[(ci+j)%3] if j==0 else idents[3+j%2]
        scale=rng.uniform(.75,1.08) if j==0 else rng.uniform(.7,1.25)
        if ci==len(clusters)-1:scale*=.75
        x=cx+(rng.uniform(-2.5,2.5) if j else 0);y=cy+(rng.uniform(-2.2,2.2) if j else 0)
        if not allowed(x,y,radius[ident]*scale+.2):continue
        yaw=rng.uniform(-180,180)
        add('SG_NaturalStone_%02d_%d'%(ci,j),ident,(x*100,y*100,0),scale=(scale,scale,scale),ground=True,rotation=[rng.uniform(-6,6),yaw,rng.uniform(-5,5)])
plan={'owner':'Sobanggun.FireStation.StoneworkPlacement.V1','replacements':replacements,'items':items,'landscape_material':'/Game/Assets/SobanggunEnvironment/FireStationTerrain/Material/M_FS_Landscape','baseline_map_sha256':'3bf197005d80cf9462189663c25157669921c54f4cbb0a9d4d599511075a6626','scope':'자연석 5종, 석축 A/B와 끝/덮개, 계단 옆면/참. 기존 건물 및 기능 액터 이동 없음.'}
(P/'Scripts/FireStationStoneworkLayout.json').write_text(json.dumps(plan,ensure_ascii=False,indent=2),encoding='utf-8')
(OUT/'PlacementPlan.json').write_text(json.dumps(plan,ensure_ascii=False,indent=2),encoding='utf-8')
print('STONEWORK_LAYOUT_READY',len(replacements),'replacements',len(items),'new',sum(i.get('snap_to_landscape',False) for i in items),'rocks')
