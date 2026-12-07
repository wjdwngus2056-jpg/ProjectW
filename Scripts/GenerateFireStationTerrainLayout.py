"""기존 키트의 피벗/크기를 유지한 연결 마당 배치 명세를 만든다."""
import json, math, copy, random
from pathlib import Path
P=Path(__file__).resolve().parent.parent
OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
old=json.loads((OUT/'before/FireStationModelLayout.json').read_text(encoding='utf-8'))
items=[]
new_roots={'SG_MainHall':(2700,-750,360),'SG_EquipmentWing':(-1200,-2000,120),'SG_CrewWing':(300,2200,240),'SG_GatePavilion':(-2400,-800,0)}
for item in old['items']:
    label=item['label']; i=copy.deepcopy(item)
    if i['kind']=='blueprint':i['location']=list(new_roots[label])
    elif label=='SG_MissionNoticeBoard':i['location']=[0,-300,120]
    elif label.startswith(('SG_DispatchPole','SG_DispatchFlag','SG_DispatchCircle')):
        i['location'][0]-=970;i['location'][1]-=150
    elif label.startswith(('SG_GatePole','SG_GateFlag')):
        i['location'][0]-=740;i['location'][1]-=350
    elif '/02_EquipmentWing/Props' in i['folder']:
        i['location']=[a+b for a,b in zip(i['location'],[-570,-720,120])]
    elif label=='SG_CrewLadder':
        i['location']=[450,1800,240]
        # 작업 중 에디터 저장본에서 조정된 수직 사다리 방향을 유지한다.
        i['rotation']=[0,0,0]
    elif '/06_Well' in i['folder']:
        i['location']=[a+b for a,b in zip(i['location'],[-83,15,120])]
    else:continue
    items.append(i)

prop='/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_'
base='/Game/Assets/SobanggunEnvironment/FireStationBase/Mesh/SM_Sobanggun_'
terrain='/Game/Assets/SobanggunEnvironment/FireStationTerrain/Mesh/SM_Sobanggun_'
def add(label,asset,pos,yaw=0,scale=(1,1,1),folder='Gwancheong/00_Terrain/Stonework',solid=True):
    items.append({'label':label,'asset':asset,'location':list(pos),'rotation':[0,yaw,0],'scale':list(scale),'folder':folder,'kind':'mesh','solid':solid})
def line(prefix,p,q,z,asset=prop+'StraightWall',length=300,folder='Gwancheong/04_Walls'):
    dx,dy=q[0]-p[0],q[1]-p[1];dist=math.hypot(dx,dy);n=math.ceil(dist/length)
    for i in range(n):add(prefix+'_%02d'%i,asset,(p[0]+dx*i/n,p[1]+dy*i/n,z),math.degrees(math.atan2(dy,dx)),(dist/n/length,1,1),folder)
# 외곽 전체를 닫는 사각형 대신 건물 뒤/마당 경계를 따라 짧게 나눈 담장.
line('SG_EntryWallSouth',(-2400,-1500),(-2400,-800),0)
line('SG_EntryWallNorth',(-2400,100),(-2400,1000),0)
line('SG_WorkWall',(-1700,-2400),(400,-2400),120)
line('SG_CrewWall',(-1000,2600),(1000,2600),240)
# 코너의 두 팔은 각각 1.5m다. Blender +X/+Y는 UE +X/-Y이므로 yaw -90.
line('SG_UpperRearWall',(3500,-1400),(3500,1050),360)
line('SG_UpperNorthWall',(2300,1200),(3350,1200),360)
add('SG_UpperWallCorner',prop+'CornerWall',(3500,1200,360),-90,folder='Gwancheong/04_Walls')

def retaining(prefix,x,ya,yb,z):
    line(prefix,(x,ya),(x,yb),z,terrain+'FS_RetainingLow',300,'Gwancheong/00_Terrain/Stonework')
for row in range(2):
    retaining('SG_UpperRetaining_S_%d'%row,1530,-1400,-320,120+row*120)
    retaining('SG_UpperRetaining_N_%d'%row,1530,320,1200,120+row*120)
retaining('SG_ArrivalRetaining_S',-1360,-1200,-670,0)
retaining('SG_ArrivalRetaining_N',-1360,-30,1100,0)
line('SG_CrewRetaining_W',(-1000,1040),(-320,1040),120,terrain+'FS_RetainingLow',300,'Gwancheong/00_Terrain/Stonework')
line('SG_CrewRetaining_E',(320,1040),(1000,1040),120,terrain+'FS_RetainingLow',300,'Gwancheong/00_Terrain/Stonework')
for label,pos,yaw in [('Arrival',(-1600,-350,0),90),('MainLower',(1050,0,120),90),('MainUpper',(1290,0,240),90),('Crew',(0,800,120),180)]:
    add('SG_TerraceStair_'+label,terrain+'FS_StairFlight',pos,yaw)

rng=random.Random(1207)
def path(prefix,p,q,z,spacing=110):
    dx,dy=q[0]-p[0],q[1]-p[1];n=max(1,int(math.hypot(dx,dy)/spacing));yaw=math.degrees(math.atan2(dy,dx))-90
    for i in range(n+1):
        t=i/n;add(prefix+'_%02d'%i,base+'FS_PaverStone',(p[0]+dx*t,p[1]+dy*t,z+1),yaw+rng.uniform(-2,2),(1.25,1,1),folder='Gwancheong/00_Terrain/Paths')
path('SG_EntryPath',(-2340,-350),(-1740,-350),0)
path('SG_MiddlePath',(-1250,-350),(850,-350),120)
path('SG_UpperPath',(1700,0),(1850,0),360)
path('SG_NoticePath',(-240,-350),(-200,-580),120)
path('SG_CrewPath',(0,1180),(0,1550),240)
path('SG_WellPath',(-900,-670),(-900,-900),120)
for i in range(7):add('SG_WorkDrain_%02d'%i,base+'FS_DrainSegment',(-1500+i*100,-1500,119),0,folder='Gwancheong/00_Terrain/Drainage')
layout={**old,'items':items,'functions':{'mission_panel':[0,-300,215],'portal':[-2000,500,90],'player_start':[-1214,-350,220]},
    'terrain_stage':'실제 Landscape: 126x126m / 253x253 vertices / 0.5m grid. 진입 0m, 작업 1.2m, 생활 2.4m, 본관 3.6m.',
    'landscape':{'label':'SG_FireStationLandscape','origin':[-6300,-6300,0],'scale':[50,50,25.6],'heightmap':str(OUT/'FireStation_253_Height.png'),'material':'/Game/Assets/SobanggunEnvironment/FireStationTerrain/Material/M_FS_Landscape'},
    'planting_reserves':[{'name':'진입 숲길','center_m':[-36,6],'radius_m':9},{'name':'생활마당 그늘','center_m':[-11,16],'radius_m':4},{'name':'본관 뒤 완충녹지','center_m':[43,3],'radius_m':9}],
    'building_front_vectors':{'SG_MainHall':[-1,0],'SG_EquipmentWing':[0,1],'SG_CrewWing':[0,-1],'SG_GatePavilion':[-1,0]}}
# 후속 석재 보강을 재생성 시에도 보존한다. 실제 지면에 맞춘 저장 높이를 우선 사용한다.
stone_plan=P/'Scripts/FireStationStoneworkLayout.json'
stone_applied=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001/AppliedLayout.json')
if stone_plan.exists() and stone_applied.exists():
    finish=json.loads(stone_plan.read_text(encoding='utf-8'))
    applied=json.loads(stone_applied.read_text(encoding='utf-8'))
    for item in layout['items']:
        if item['label'] in finish['replacements']:item['asset']=finish['replacements'][item['label']]
    extra_labels={item['label'] for item in finish['items']}
    layout['items'].extend(item for item in applied['items'] if item['label'] in extra_labels)
    layout['stonework_kit']='Sobanggun.FireStation.StoneworkKit.V1'
(P/'Scripts/FireStationModelLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
(OUT/'Layout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
print('TERRACED_LAYOUT_READY',len(items))
