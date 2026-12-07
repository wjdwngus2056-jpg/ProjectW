"""평탄한 마당과 석축으로 높이를 구분하고 애니메이션풍 바닥 자료를 만든다."""
import json,math,random,shutil,importlib.util,hashlib
from pathlib import Path
import numpy as np
P=Path(__file__).resolve().parent.parent
OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')
ROOT='/Game/Assets/SobanggunEnvironment/AnimeTerracesV001'
OWNER='Sobanggun.FireStation.AnimeTerraces.V1'
spec=importlib.util.spec_from_file_location('courtyard_data',P/'Scripts/GenerateFireStationCourtyard.py');base=importlib.util.module_from_spec(spec);spec.loader.exec_module(base)
POLY=[a[:2] for a in base.NODES]
items=[];edges=[]

def inside(x,y):
    result=np.zeros(np.broadcast(x,y).shape,dtype=bool)
    for (ax,ay),(bx,by) in zip(POLY,POLY[1:]+POLY[:1]):
        if ay==by:continue
        result^=((ay>y)!=(by>y))&(x<(bx-ax)*(y-ay)/(by-ay)+ax)
    return result

def court_height(x,y):
    h=np.full(np.broadcast(x,y).shape,1.2)
    h=np.where((x>=-4)&(y>=6),2.4,h)
    h=np.where(x>=6.5,3.6,h)
    return np.where((x<=-11.6)&(np.abs(y)<=7),0.,h)

def height(x,y):
    x,y=np.asarray(x),np.asarray(y);h=np.where(inside(x,y),court_height(x,y),0.)
    # 50cm 높이 격자의 경사는 석축 몸체 안에 들어가고, 계단 아래만 경사로 잇는다.
    for x0,x1,z0,z1,y0,y1 in [(-14,-11.6,0,1.2,-3.2,3.2),(.5,2.9,1.2,2.4,-3.2,3.2),(2.9,4.1,2.4,2.4,-3.2,3.2),(4.1,6.5,2.4,3.6,-3.2,3.2),(-6.4,-4,1.2,2.4,7.8,14.2)]:
        use=(x>=x0)&(x<=x1)&(y>=y0)&(y<=y1)
        h=np.where(use,z0+(z1-z0)*np.clip((x-x0)/(x1-x0),0,1)-.06,h)
    h=np.where((x>=-9.5)&(x<=-6.5)&(y>=-24.4)&(y<=-22),np.clip((y+24.4)/2.4,0,1)*1.2-.06,h)
    return h

def add(label,asset,xyz,yaw=0,scale=(1,1,1)):
    item={'label':label,'asset':asset,'location':[v*100 for v in xyz],'rotation':[0,yaw,0],'scale':list(scale),'kind':'mesh','solid':True,'folder':'Gwancheong/00_AnimeTerraces'};items.append(item);return item

def body(label,p,q,z0,top,depth=1.,coping=False):
    length=math.dist(p,q);n=max(1,math.ceil(length/3));piece=length/n;ux=(q[0]-p[0])/length;uy=(q[1]-p[1])/length;yaw=math.degrees(math.atan2(uy,ux))
    rows=round((top-z0)/1.2)
    for row in range(rows):
        for i in range(n):add(label+'_%d_%02d'%(row,i),base.STONE+('ENV_RetainingA' if (row+i)%2==0 else 'ENV_RetainingB'),(p[0]+ux*i*piece,p[1]+uy*i*piece,z0+row*1.2),yaw,(piece/3,depth,1.2/1.19))
    if coping:
        for i in range(n):add(label+'_Cap_%02d'%i,base.STONE+'ENV_Coping',(p[0]+ux*i*piece,p[1]+uy*i*piece,top-.03),yaw,(piece/3,1,1))

def build_layout():
    old=json.loads((OUT/'before/FireStationModelLayout.json').read_text(encoding='utf-8'));rng=random.Random(712)
    for raw in old['items']:
        i=json.loads(json.dumps(raw));label=i['label']
        if label.startswith(('SG_Courtyard_Retain_','SG_Courtyard_Coping_','SG_Courtyard_Underpin_')):continue
        if label.startswith('SG_Courtyard_Wall_'):
            x,y=np.array(i['location'][:2])/100;yaw=math.radians(i['rotation'][1]);u=np.array([math.cos(yaw),math.sin(yaw)]);normal=np.array([-u[1],u[0]]);length=3*i['scale'][0]
            heights=[float(court_height(*(np.array([x,y])+u*t*length+normal*.65))) for t in (.03,.5,.97)]
            top=max(heights);i['location'][2]=top*100
            if top>0:body('SG_Anime_Outer_'+label.removeprefix('SG_Courtyard_Wall_'),(x,y),(x+u[0]*length,y+u[1]*length),0,top,1.15)
        elif label.startswith('SG_Courtyard_Corner_'):
            index=int(label.rsplit('_',1)[1]);node=base.NODES[index];values=[]
            for dx in (-.65,.65):
                for dy in (-.65,.65):
                    if bool(inside(node[0]+dx,node[1]+dy)):values.append(float(court_height(node[0]+dx,node[1]+dy)))
            top=max(values);i['location'][2]=top*100
            for j,other in enumerate((base.NODES[index-1],base.NODES[index+1])):
                delta=np.array(other[:2])-node[:2];delta=delta/np.linalg.norm(delta)*1.5
                if top:body('SG_Anime_Corner_%02d_%d'%(index,j),node[:2],(node[0]+delta[0],node[1]+delta[1]),0,top,1.15)
        elif label.startswith('SG_Courtyard_Paver_'):
            ident='AN_Paver'+str(rng.randrange(5)+1);i['asset']=ROOT+'/Mesh/SM_Sobanggun_'+ident
            i['location'][1]+=rng.uniform(-9,9);i['location'][2]-=8.5;i['rotation']=[0,rng.uniform(-7,7),0];i['scale']=[rng.uniform(.92,1.08),rng.uniform(.94,1.08),1.]
        elif label.startswith('SG_Courtyard_Rock_'):
            x,y=np.array(i['location'][:2])/100;embed=.38 if label.endswith('_0') else .16;i['location'][2]=(float(height(x,y))-embed*i['scale'][2])*100
        items.append(i)
    # 모든 단차를 바깥 담장/다음 석축까지 연결한다. 면은 격자의 경사보다 앞에 둔다.
    runs=[('MainSouth',(6.35,-16),(6.35,-3.2),1.2,3.6),('MainNorthLow',(6.35,3.2),(6.35,6),1.2,3.6),('MainNorthHigh',(6.35,6),(6.35,22),2.4,3.6),
          ('LivingFrontS',(-4.15,6),(-4.15,7.8),1.2,2.4),('LivingFrontN',(-4.15,14.2),(-4.15,22),1.2,2.4),('LivingReturn',(-4.15,5.85),(6.35,5.85),1.2,2.4),
          ('EntryFrontS',(-11.75,-7.15),(-11.75,-3.2),0,1.2),('EntryFrontN',(-11.75,3.2),(-11.75,7.15),0,1.2),('EntryReturnS',(-20,-7.15),(-11.75,-7.15),0,1.2),('EntryReturnN',(-20,7.15),(-11.75,7.15),0,1.2)]
    for label,p,q,low,top in runs:
        body('SG_Anime_Terrace_'+label,p,q,low,top,coping=True);edges.append({'label':label,'p_m':p,'q_m':q,'low_m':low,'top_m':top})
    stair='/Game/Assets/SobanggunEnvironment/FireStationTerrain/Mesh/SM_Sobanggun_FS_StairFlight'
    add('SG_Anime_ServiceStair',stair,(-8,-24.4,0),180,(.5,1,1))
    for side in (-1,1):add('SG_Anime_ServiceCheek_'+str(side),base.STONE+'ENV_StairCheek',(-8+side*1.75,-24.4,0),180)
    for name,y,z in [('Foot',-25.6,.01),('Top',-22,1.21)]:add('SG_Anime_ServiceLanding_'+name,base.STONE+'ENV_Landing',(-8,y,z),180,(.5,1,1))
    return {**old,'items':items,'landscape':{**old['landscape'],'material':ROOT+'/Material/M_AnimeCourtyard','heightmap':str(OUT/'Height253.png')},'anime_terraces':OWNER,'retaining_edges':edges,'terrain_stage':'애니메이션풍 다짐흙 + 석축으로 감싼 수직 단차. 건물/기능 위치 유지.'}

def maps():
    axis=np.linspace(-63,63,253);x,y=np.meshgrid(axis,axis);h=height(x,y);raw=np.rint(32768+h*500).astype(np.uint16)
    base.png(OUT/'Height253.png',raw,16);base.png(OUT/'HeightPacked.png',np.stack([raw>>8,raw&255,np.zeros_like(raw),np.full_like(raw,255)],axis=-1));np.save(OUT/'height_m.npy',h)
    n=1536;axis=np.linspace(-63,63,n);x,y=np.meshgrid(axis,axis)
    # 큰 색면의 낮은 대비를 유지한다. 작은 돌의 반복 무늬는 넣지 않는다.
    tone=np.zeros_like(x)
    for cx,cy,sx,sy,amount in [(-12,-12,12,8,.008),(9,10,15,10,-.006),(18,-8,8,14,.005),(-25,2,15,12,-.006)]:tone+=amount*np.exp(-((x-cx)/sx)**2-((y-cy)/sy)**2)
    color=np.array([.48,.455,.397])[None,None,:]+tone[:,:,None]
    distance=np.full_like(x,1000.)
    routes=[[(-50,-3),(-29,-2),(-18,0),(-14,0)],[(-11.3,0),(.5,0)],[(6.8,0),(13,0)],[(-11,-3),(-13,-8),(-13.5,-16)],[(-8,4),(-6.5,11),(-3,11),(1,11)],[(-13,-16),(-8,-20),(-8,-28),(-24,-28),(-27,-3)]]
    for route in routes:
        for a,b in zip(route,route[1:]):distance=np.minimum(distance,base.dist_segment(x,y,a,b)[0])
    walked=(1-base.smooth((distance-.6)/.9))*.68;color=color*(1-walked[:,:,None])+np.array([.452,.433,.382])[None,None,:]*walked[:,:,None]
    # 석축 밑의 좁고 연한 흙 띠로 지면과 마감 부재를 연결한다.
    contact=np.zeros_like(x)
    for e in edges:
        d,_=base.dist_segment(x,y,e['p_m'],e['q_m']);contact=np.maximum(contact,np.exp(-(d/.33)**2)*.055)
    color*=1-contact[:,:,None];base.png(OUT/'GroundColor.png',np.clip(color*255,0,255))
    n=512;rng=np.random.default_rng(712);f=np.fft.fftfreq(n);fy,fx=np.meshgrid(f,f);a=rng.normal(size=(n,n));a=np.fft.ifft2(np.fft.fft2(a)*np.exp(-2*math.pi**2*1.5**2*(fx*fx+fy*fy))).real;a/=a.std()
    du=(np.roll(a,-1,1)-np.roll(a,1,1))*.012;dv=(np.roll(a,-1,0)-np.roll(a,1,0))*.012;normal=np.stack([-du,dv,np.ones_like(a)],axis=-1);normal/=np.linalg.norm(normal,axis=-1)[:,:,None];base.png(OUT/'SoilNormal.png',(normal*.5+.5)*255)

def main():
    OUT.mkdir(parents=True,exist_ok=True);(OUT/'before').mkdir(exist_ok=True)
    for file in (P/'Content/Level/L_Prototype_FireStation.umap',P/'Scripts/FireStationModelLayout.json'):
        if not (OUT/'before'/file.name).exists():shutil.copy2(file,OUT/'before'/file.name)
    if not (OUT/'before/Assets.json').exists():
        inventory=[{'path':str(f.relative_to(P)).replace('\\','/'),'sha256':hashlib.sha256(f.read_bytes()).hexdigest()} for f in (P/'Content/Assets').rglob('*.uasset')]
        (OUT/'before/Assets.json').write_text(json.dumps(inventory,indent=2),encoding='utf-8')
    layout=build_layout();(OUT/'Layout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8');maps()
    (OUT/'Spec.json').write_text(json.dumps({'root':ROOT,'owner':OWNER,'map':layout['map'],'surfaces':['painted packed earth','embedded stylized granite'],'preserve_building_positions':True,'terrain_slopes_hidden_inside_stonework':True},indent=2),encoding='utf-8');print('ANIME_TERRACE_DATA_READY',len(items),len(edges))
if __name__=='__main__':main()
