"""연결된 외곽·작은 마당·Landscape 높이와 새 표면 자료를 만든다. 기존 에셋은 읽기 전용."""
import json,math,random,struct,zlib,shutil,hashlib
from pathlib import Path
import numpy as np

P=Path(__file__).resolve().parent.parent
OUT=Path('D:/MyProject/artifacts/sobanggun-courtyard-rework-20261207/v001')
OWNER='Sobanggun.FireStation.CourtyardRework.V1'
PROP='/Game/Assets/SobanggunGwancheong/Mesh/SM_Sobanggun_'
STONE='/Game/Assets/SobanggunEnvironment/StoneworkKit/Mesh/SM_Sobanggun_'
BASE='/Game/Assets/SobanggunEnvironment/FireStationBase/Mesh/SM_Sobanggun_'
GV='/Game/Assets/SobanggunBuildings/MainHallGateKit/Mesh/SM_Sobanggun_'
SW='/Game/Assets/SobanggunBuildings/SideWingKit/Mesh/SM_Sobanggun_'
ROOT='/Game/Assets/SobanggunEnvironment/CourtyardReworkV001'
# 북쪽으로 우회하는 비정형 외곽. 중앙 문루와 남측 작업 출입구만 개방한다.
NODES=[(-20,-4.5,0),(-20,-19,0),(-15,-19,1.2),(-15,-22,1.2),(5,-22,1.2),(5,-16,1.2),(25,-16,3.6),(25,18,3.6),(10,18,2.4),(10,22,2.4),(-6,22,2.4),(-6,18,2.4),(-17,18,1.2),(-17,10,0),(-20,10,0),(-20,4.5,0)]
ROOTS={'SG_MainHall':([1900,-750,360],90),'SG_EquipmentWing':([-750,-1550,120],90),'SG_CrewWing':([400,650,240],90),'SG_GatePavilion':([-2000,-450,0],90)}
items=[]
def add(label,asset,xyz,yaw=0,scale=(1,1,1),solid=True,folder='Gwancheong/00_Courtyard'):
    item={'label':label,'asset':asset,'location':[float(v)*100 for v in xyz],'rotation':[0,yaw,0],'scale':list(scale),'kind':'mesh','solid':solid,'folder':folder};items.append(item);return item
def clamp(v):return np.clip(v,0,1)
def smooth(v):v=clamp(v);return v*v*(3-2*v)
def dist_segment(x,y,p,q):
    dx,dy=q[0]-p[0],q[1]-p[1];t=clamp(((x-p[0])*dx+(y-p[1])*dy)/(dx*dx+dy*dy))
    return np.hypot(x-p[0]-t*dx,y-p[1]-t*dy),t
def height(x,y):
    h=.2+.022*x+.006*y+14*np.exp(-((x-46)/14)**2-((y-8)/45)**2)+9*np.exp(-((y+43)/13)**2-((x-10)/36)**2)+12*np.exp(-((y-45)/14)**2-((x-18)/38)**2)
    h+=8*smooth((x-28)/35)+.12*np.sin(x*.36+y*.11)*np.cos(y*.27)
    def pad(bounds,z,feather=2.5):
        nonlocal h
        a,b,c,d=bounds;distance=np.maximum(np.maximum(a-x,x-b),np.maximum(c-y,y-d));w=1-smooth(distance/feather);h=h*(1-w)+z*w
    pad((-18,4,-22,19),1.2,3)
    pad((-4,10,6,22),2.4,2)
    pad((2.9,6.5,3,7),2.4,1)
    pad((6.5,26,-16,18),3.6,3)
    pad((-24,-14,-7,8),0,3)
    # 문루 진입로와 남측 작업 출입구의 우회로.
    road=[(-52,-4,-.6),(-29,-2,0),(-21,0,0),(-20,-13,.2),(-22,-27,1.2),(-8,-28,1.2),(-8,-22,1.2)]
    best=np.full_like(x,1e6);road_h=np.zeros_like(x)
    for a,b in zip(road,road[1:]):
        distance,t=dist_segment(x,y,a,b);use=distance<best;road_h=np.where(use,a[2]+t*(b[2]-a[2]),road_h);best=np.minimum(best,distance)
    w=1-smooth((best-1.7)/1.5);h=h*(1-w)+road_h*w
    # 담장 지반은 외곽 높이 변화에 맞추되 벽체는 수평 구간으로 나눠 계단식으로 배치한다.
    for a,b in zip(NODES,NODES[1:]):
        distance,t=dist_segment(x,y,a,b);w=1-smooth((distance-.38)/.8);z=a[2]+t*(b[2]-a[2]);h=h*(1-w)+z*w
    # 계단이 붙는 석축 앞은 낮은 마당 높이, 상단은 다음 마당 높이로 유지한다.
    for edge,z0,z1,ya,yb in [(-11.6,0,1.2,-3.2,3.2),(6.5,1.2,3.6,-13,-3.2),(6.5,2.4,3.6,3.2,17),(-4,1.2,2.4,7,19)]:
        within=(x>edge-3.5)&(x<edge+.5)&(y>ya)&(y<yb)
        h=np.where(within,z0+(z1-z0)*clamp((x-(edge-.5))/.5),h)
    for x0,x1,z0,z1,y0,y1 in [(-14,-11.6,0,1.2,-3.2,3.2),(.5,2.9,1.2,2.4,-3.2,3.2),(2.9,4.1,2.4,2.4,-3.2,3.2),(4.1,6.5,2.4,3.6,-3.2,3.2),(-6.4,-4,1.2,2.4,7.8,14.2)]:
        outside=np.maximum(np.maximum(x0-x,x-x1),np.maximum(y0-y,y-y1));w=1-smooth(outside/.35)
        ramp=z0+(z1-z0)*clamp((x-x0)/(x1-x0))-.045;h=h*(1-w)+ramp*w
    return h
def line(prefix,p,q,z0,z1=None,asset=None,length=3,trim0=0,trim1=0,folder='Gwancheong/04_Walls'):
    asset=asset or PROP+'StraightWall';z1=z0 if z1 is None else z1
    dx,dy=q[0]-p[0],q[1]-p[1];distance=math.hypot(dx,dy);ux,uy=dx/distance,dy/distance;usable=distance-trim0-trim1
    if usable<=.05:return
    n=math.ceil(usable/length);piece=usable/n
    for i in range(n):
        d=trim0+i*piece;t=d/distance;z=z0+(z1-z0)*t
        add(prefix+'_%02d'%i,asset,(p[0]+ux*d,p[1]+uy*d,z),math.degrees(math.atan2(dy,dx)),(piece/length,1,1),folder=folder)
def build_layout():
    old=json.loads((OUT/'before/FireStationModelLayout.json').read_text(encoding='utf-8'))
    # 현재 제작물 중 건물/업무 소품만 유지한다. 경계·길·석축·바위는 새 배치로 교체한다.
    for raw in old['items']:
        label=raw['label'];i=json.loads(json.dumps(raw))
        if label in ROOTS:i['location'],yaw=ROOTS[label];i['rotation']=[0,yaw,0];items.append(i);continue
        if label.startswith(('SG_EquipmentRack','SG_RopeCoil','SG_PorchBucket')):
            old_root=next(j for j in old['items'] if j['label']=='SG_EquipmentWing');new,yaw=ROOTS['SG_EquipmentWing'];angle=math.radians(yaw-old_root['rotation'][1]);dx=i['location'][0]-old_root['location'][0];dy=i['location'][1]-old_root['location'][1]
            i['location']=[new[0]+dx*math.cos(angle)-dy*math.sin(angle),new[1]+dx*math.sin(angle)+dy*math.cos(angle),i['location'][2]];i['rotation'][1]+=math.degrees(angle);items.append(i)
        elif label=='SG_CrewLadder':i['location']=[550,1600,240];items.append(i)
        elif label=='SG_MissionNoticeBoard':i['location']=[-600,-450,120];i['rotation']=[0,90,0];items.append(i)
        elif label.startswith(('SG_StoneWell','SG_WellBucket')):i['location'][0]-=450;i['location'][1]-=800;items.append(i)
        elif label.startswith(('SG_DispatchPole','SG_DispatchFlag','SG_DispatchCircle')):i['location'][0]+=350;i['location'][1]+=100;items.append(i)
        elif label.startswith(('SG_GatePole','SG_GateFlag')):i['location'][0]+=400;i['location'][1]+=350;items.append(i)
    corner_yaws={frozenset([(1,0),(0,-1)]):0,frozenset([(-1,0),(0,-1)]):-90,frozenset([(-1,0),(0,1)]):180,frozenset([(1,0),(0,1)]):90}
    for i,node in enumerate(NODES[1:-1],1):
        dirs=[]
        for other in (NODES[i-1],NODES[i+1]):
            dx,dy=other[0]-node[0],other[1]-node[1];d=math.hypot(dx,dy);dirs.append((round(dx/d),round(dy/d)))
        add('SG_Courtyard_Corner_%02d'%i,PROP+'CornerWall',node,corner_yaws[frozenset(dirs)],folder='Gwancheong/04_Walls')
        if node[2]>0 and (NODES[i-1][2]!=node[2] or NODES[i+1][2]!=node[2]):
            for j,(dx,dy) in enumerate(dirs):line('SG_Courtyard_Underpin_%02d_%d'%(i,j),(node[0],node[1]),(node[0]+dx*1.5,node[1]+dy*1.5),node[2]-1.2,asset=STONE+'ENV_RetainingA',trim0=0,trim1=0,folder='Gwancheong/00_Courtyard/Foundations')
    for i,(a,b) in enumerate(zip(NODES,NODES[1:])):
        if i==3: # 남측 3m 출입구: 전체 구간을 막지 않고 문틀/기와로 출입구를 명확히 만든다.
            line('SG_Courtyard_Wall_%02da'%i,a,(-9.5,-22),a[2],a[2],trim0=1.5)
            line('SG_Courtyard_Wall_%02db'%i,(-6.5,-22),b,a[2],b[2],trim1=1.5)
        else:line('SG_Courtyard_Wall_%02d'%i,a,b,a[2],b[2],trim0=1.5 if i else 0,trim1=1.5 if i<len(NODES)-2 else 0)
    for side,x in [('L',-9.65),('R',-6.35)]:add('SG_ServiceGate_Post_'+side,PROP+'RedColumn',(x,-22,1.2),0,folder='Gwancheong/05_Gate/ServiceGate')
    add('SG_ServiceGate_Header',GV+'GV_BeamBay',(-9.65,-22,4.0),0,(1.1,1,1),folder='Gwancheong/05_Gate/ServiceGate')
    add('SG_ServiceGate_Roof',SW+'SW_RoofBay',(-9.5,-22,4.25),0,folder='Gwancheong/05_Gate/ServiceGate')
    # 큰 건물 대신 짧은 출입 지붕을 재사용한다. 양 끝 박공은 기존 키트 부재다.
    for side,x,yaw in [('L',-9.5,0),('R',-6.5,180)]:add('SG_ServiceGate_Gable_'+side,SW+'SW_GableEnd',(x,-22,4.25),yaw,folder='Gwancheong/05_Gate/ServiceGate')
    for prefix,p,q,z,rows in [('MainSouth',(6.5,-13),(6.5,-3.2),1.2,2),('MainNorth',(6.5,3.2),(6.5,17),2.4,1),('LivingFront',(-4,7),(-4,7.8),1.2,1),('LivingFrontN',(-4,14.2),(-4,19),1.2,1),('EntrySouth',(-11.6,-7),(-11.6,-3.2),0,1),('EntryNorth',(-11.6,3.2),(-11.6,7),0,1)]:
        for row in range(rows):line('SG_Courtyard_Retain_'+prefix+'_'+str(row),p,q,z+row*1.2,asset=STONE+('ENV_RetainingA' if row%2==0 else 'ENV_RetainingB'),folder='Gwancheong/00_Courtyard/Terraces')
        line('SG_Courtyard_Coping_'+prefix,p,q,z+rows*1.2-.02,asset=STONE+'ENV_Coping',folder='Gwancheong/00_Courtyard/Terraces')
    for label,x,y,z in [('Entry',-14,0,0),('MainLower',.5,0,1.2),('MainUpper',4.1,0,2.4),('Living',-6.4,11,1.2)]:
        add('SG_Courtyard_Stair_'+label,'/Game/Assets/SobanggunEnvironment/FireStationTerrain/Mesh/SM_Sobanggun_FS_StairFlight',(x,y,z),90,folder='Gwancheong/00_Courtyard/Terraces')
        for side in (-1,1):add('SG_Courtyard_Cheek_'+label+str(side),STONE+'ENV_StairCheek',(x,y+side*3.35,z),90,folder='Gwancheong/00_Courtyard/Terraces')
    for label,x,y,z in [('EntryFoot',-15.2,0,0),('EntryTop',-11.6,0,1.2),('MainFoot',-.7,0,1.2),('MainMid',2.9,0,2.4),('MainTop',6.5,0,3.6),('LivingFoot',-7.6,11,1.2),('LivingTop',-4,11,2.4)]:add('SG_Courtyard_Landing_'+label,STONE+'ENV_Landing',(x,y,z+.01),90,folder='Gwancheong/00_Courtyard/Terraces')
    # 중간참 양옆을 받쳐 계단 옆 마감 사이에 지형 틈이 드러나지 않게 한다.
    for side in (-1,1):add('SG_Courtyard_MidCheek_'+str(side),STONE+'ENV_RetainingEnd',(2.9,side*3.35,1.2),0,(1.2/.86,.54/.86,1.4/1.19),folder='Gwancheong/00_Courtyard/Terraces')
    rng=random.Random(803)
    for prefix,a,b,z in [('Entry',(-18.2,0),(-15.8,0),0),('Middle',(-10.7,0),(-1.8,0),1.2),('Upper',(8,0),(12,0),3.6),('Living',(-2.6,11),(.2,11),2.4)]:
        n=max(1,round(math.dist(a,b)/1.3))
        for j in range(n+1):
            t=j/n;add('SG_Courtyard_Paver_'+prefix+'_%02d'%j,BASE+'FS_PaverStone',(a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,z+.005),90+rng.uniform(-4,4),(1.2,.9,1),folder='Gwancheong/00_Courtyard/Paths')
    for j in range(6):add('SG_Courtyard_Drain_%02d'%j,BASE+'FS_DrainSegment',(-15+j,-20.8,1.19),folder='Gwancheong/00_Courtyard/Drainage')
    rock_ids=['ENV_BoulderA','ENV_BoulderB','ENV_BoulderC','ENV_FieldRockA','ENV_FieldRockB']
    for ci,(cx,cy) in enumerate([(-22,-15),(-17,-24),(-2,-25),(10,-19),(28,-12),(28,5),(26,21),(12,25),(-8,25),(-21,15),(-2,-8),(-7,15)]):
        for j in range(4):
            ident=rock_ids[ci%3] if j==0 else rock_ids[3+j%2];scale=rng.uniform(.75,1.15) if j==0 else rng.uniform(.6,1.1)
            if ci>=10:scale*=.62
            x=cx+(rng.uniform(-2,2) if j else 0);y=cy+(rng.uniform(-1.6,1.6) if j else 0)
            # 지형이 꺾이는 부분에 묻어 배치하고 중앙 주 통로를 비운다.
            z=float(height(np.array(x),np.array(y)))-(.38 if j==0 else .16)*scale
            item=add('SG_Courtyard_Rock_%02d_%d'%(ci,j),STONE+ident,(x,y,z),rng.uniform(-180,180),(scale,scale,scale),folder='Gwancheong/00_Courtyard/NaturalStone');item['rotation'][0]=rng.uniform(-6,6);item['rotation'][2]=rng.uniform(-5,5)
    result={**old,'items':items,'functions':{'mission_panel':[-600,-450,215],'portal':[-1650,600,90],'player_start':[-1550,0,94]},'terrain_stage':'연속 외곽 + 축소된 3개 마당 + 계단 중간참. 실제 Landscape 126m.','building_front_vectors':{k:[-1,0] for k in ROOTS},'landscape':{**old['landscape'],'material':ROOT+'/Material/M_CourtyardLandscape','heightmap':str(OUT/'Height253.png')},'courtyard_rework':OWNER,'boundary_nodes_m':NODES,'planting_reserves':[{'name':'작업마당 식재 공간','center_m':[-2,-8],'radius_m':2.2},{'name':'생활마당 식재 공간','center_m':[-7,15],'radius_m':2.2}]}
    return result
def png(path,array,depth=8):
    array=np.asarray(array);h,w=array.shape[:2];c=1 if array.ndim==2 else array.shape[2];raw=array.astype('>u2' if depth==16 else 'u1').tobytes();stride=w*c*(depth//8)
    def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,depth,0 if c==1 else 6 if c==4 else 2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+raw[i*stride:(i+1)*stride] for i in range(h)),8))+chunk(b'IEND',b''))
def maps():
    axis=np.linspace(-63,63,253);x,y=np.meshgrid(axis,axis);h=height(x,y);raw=np.rint(32768+h*500).astype(np.uint16)
    png(OUT/'Height253.png',raw,16);png(OUT/'HeightPacked.png',np.stack([raw>>8,raw&255,np.zeros_like(raw),np.full_like(raw,255)],axis=-1));np.save(OUT/'height_m.npy',h)
    n=1024;rng=np.random.default_rng(803);f=np.fft.fftfreq(n);fy,fx=np.meshgrid(f,f);r2=fx*fx+fy*fy
    def noise(sigma):
        a=np.fft.ifft2(np.fft.fft2(rng.normal(size=(n,n)))*np.exp(-2*math.pi**2*sigma*sigma*r2)).real;return a/max(a.std(),1e-8)
    broad,medium,fine=noise(32),noise(5),noise(1)
    for role,base,heights,rough in [('Soil',(.43,.35,.265),broad*.0012+medium*.0003+fine*.00005,.9),('Rock',(.32,.34,.31),broad*.002+medium*.0007+fine*.00015,.87)]:
        color=np.array(base)[None,None,:]+(broad*.015+medium*.012+fine*.01)[:,:,None]
        png(OUT/(role+'Color.png'),np.clip(color*255,0,255));du=(np.roll(heights,-1,1)-np.roll(heights,1,1))/(4/n);dv=(np.roll(heights,-1,0)-np.roll(heights,1,0))/(4/n);normal=np.stack([-du,dv,np.ones_like(du)],axis=-1);normal/=np.linalg.norm(normal,axis=-1)[:,:,None];png(OUT/(role+'Normal.png'),(normal*.5+.5)*255);png(OUT/(role+'Rough.png'),np.clip((rough+.025*medium)*255,0,255))
    yy,xx=np.meshgrid(np.arange(n)/n*32,np.arange(n)/n*32,indexing='ij');ix=np.floor(xx).astype(int);iy=np.floor(yy).astype(int);seeds=rng.uniform(.1,.9,(32,32,2));values=rng.uniform(0,1,(32,32));d1=np.full((n,n),1e6);d2=d1.copy();v=np.zeros_like(d1)
    for dx in (-1,0,1):
        for dy in (-1,0,1):
            a=(ix+dx)%32;b=(iy+dy)%32;d=np.hypot(xx-(ix+dx+seeds[b,a,0]),yy-(iy+dy+seeds[b,a,1]));near=d<d1;d2=np.where(near,d1,np.minimum(d2,d));v=np.where(near,values[b,a],v);d1=np.minimum(d1,d)
    stone=smooth((d2-d1-.025)/.14);color=np.array([.34,.29,.225])[None,None,:]*(1-stone[:,:,None])+(np.array([.40,.39,.355])[None,None,:]+(v-.5)[:,:,None]*.16)*stone[:,:,None];png(OUT/'GravelColor.png',np.clip(color*255,0,255));heights=stone*.012+.0004*medium;du=(np.roll(heights,-1,1)-np.roll(heights,1,1))/(4/n);dv=(np.roll(heights,-1,0)-np.roll(heights,1,0))/(4/n);normal=np.stack([-du,dv,np.ones_like(du)],axis=-1);normal/=np.linalg.norm(normal,axis=-1)[:,:,None];png(OUT/'GravelNormal.png',(normal*.5+.5)*255);png(OUT/'GravelRough.png',np.clip((.86+.04*v)*255,0,255))
    axis=np.linspace(-63,63,n);x,y=np.meshgrid(axis,axis);hh=height(x,y);gy,gx=np.gradient(hh,126/(n-1));slope=np.hypot(gx,gy)
    routes=[[(-46,-3),(-27,-2),(-18,0),(-14,0)],[(-11.3,0),(.5,0)],[(6.8,0),(12,0)],[(-10,0),(-12,-7),(-13.5,-16)],[(-8,4),(-6.5,11),(-3,11),(1,11)],[(-13,-16),(-10,-18),(-8,-22),(-8,-28),(-22,-27),(-26,-13),(-27,-2)]]
    distance=np.full_like(x,1e6)
    for route in routes:
        for a,b in zip(route,route[1:]):distance=np.minimum(distance,dist_segment(x,y,a,b)[0])
    gravel=(1-smooth((distance-.75)/.9))*.9;wet=np.exp(-((x+13.5)**2+(y+16)**2)/3)*.8;rock=smooth((slope-.48)/.7)*.9
    png(OUT/'SurfaceMasks.png',np.clip(np.stack([gravel,wet,rock,np.ones_like(x)],axis=-1)*255,0,255));png(OUT/'MacroVariation.png',np.clip(np.repeat((.91+.025*broad)[:,:,None],3,axis=2)*255,0,255));png(OUT/'Black.png',np.zeros((4,4,3),dtype=np.uint8))
def main():
    OUT.mkdir(parents=True,exist_ok=True);before=OUT/'before';before.mkdir(exist_ok=True)
    for path in [P/'Content/Level/L_Prototype_FireStation.umap',P/'Scripts/FireStationModelLayout.json']:
        if not (before/path.name).exists():shutil.copy2(path,before/path.name)
    plan=build_layout();(OUT/'Layout.json').write_text(json.dumps(plan,ensure_ascii=False,indent=2),encoding='utf-8');maps()
    (OUT/'Spec.json').write_text(json.dumps({'owner':OWNER,'root':ROOT,'map':plan['map'],'height_scale':[50,50,25.6],'rollback_commit':'6bbeffa','surfaces':['Soil','Gravel','Rock','WetSoil'],'new_assets_only':True},indent=2),encoding='utf-8')
    print('COURTYARD_DATA_READY',len(plan['items']))
if __name__=='__main__':main()
