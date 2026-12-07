"""Blender Python: 실제 Landscape용 16bit 높이맵과 석축/계단 모듈을 제작한다."""
import bpy, bmesh, math, json, sys, random, zlib, struct, shutil
from pathlib import Path
import numpy as np
from mathutils import Vector

ROOT=Path('D:/MyProject/artifacts/sobanggun-firestation-landscape-20261207/v001')
PROJECT=Path('D:/MyProject/ProjectW/ProjectW')
QUALITY=Path('D:/MyProject/artifacts/sobanggun-model-quality-pass-20261207/v001')
ROOT.mkdir(parents=True,exist_ok=True)
backup=ROOT/'before'; backup.mkdir(exist_ok=True)
for rel in ['Content/Level/L_Prototype_FireStation.umap','Scripts/FireStationModelLayout.json','Scripts/InspectFireStationModels.py']:
    dst=backup/Path(rel).name
    if not dst.exists(): shutil.copy2(PROJECT/rel,dst)

def png(path,array,depth=8):
    h,w=array.shape[:2]; channels=1 if array.ndim==2 else array.shape[2]
    raw=array.astype('>u2' if depth==16 else 'u1').tobytes(); stride=w*channels*(depth//8)
    def chunk(key,data): return struct.pack('>I',len(data))+key+data+struct.pack('>I',zlib.crc32(key+data)&0xffffffff)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,depth,0 if channels==1 else 2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+raw[i*stride:(i+1)*stride] for i in range(h)),8))+chunk(b'IEND',b''))

def smooth(x):
    x=np.clip(x,0,1); return x*x*(3-2*x)

def terrain(x,y):
    # 외곽의 완만한 능선. 평탄한 활동 마당은 아래에서 지형 자체에 새긴다.
    h=.8+.030*x+.012*y+2.1*np.exp(-((x-43)/22)**2-((y-13)/35)**2)+1.4*np.exp(-((x+5)/30)**2-((y-42)/15)**2)
    h+=.22*np.sin(x*.12+y*.045)+.16*np.cos(y*.18-x*.03)
    def pad(h,bounds,z,feather=4):
        a,b,c,d=bounds; outside=np.maximum(np.maximum(a-x,x-b),np.maximum(c-y,y-d))
        alpha=1-smooth(outside/feather); return h*(1-alpha)+z*alpha
    h=pad(h,(-33,-16,-15,11),0,4)
    h=pad(h,(-13,10.5,-12,12),1.2,3)
    h=pad(h,(-17,4,-24,-8),1.2,3)
    h=pad(h,(-10,10,10.4,26),2.4,3)
    h=pad(h,(15.3,35,-14,12),3.6,4)
    # 옹벽 앞은 낮은 마당 높이를 유지한다. 반 미터 전이부만 돌 안에 감춘다.
    for a,b,c,d,z0,z1,edge in [(10.5,15.3,-14,12,1.2,3.6,14.8),(-17,-13,-12,11,0,1.2,-14.1)]:
        weight=((x>=a)&(x<=b)).astype(float)*(1-smooth(np.maximum(c-y,y-d)/.7))
        level=z0+(z1-z0)*np.clip((x-edge)/.5,0,1)
        h=h*(1-weight)+level*weight
    weight=((y>=8)&(y<=10.4)).astype(float)*(1-smooth(np.maximum(-10-x,x-10)/.7))
    level=1.2+1.2*np.clip((y-9.9)/.5,0,1);h=h*(1-weight)+level*weight
    # 계단 아래도 연속된 Landscape 경사면이며 돌 디딤면은 조금 위로 올린다.
    for x0,x1,y0,y1,z0,z1 in [(-16,-13.6,-6.7,-.3,0,1.2),(10.5,15.3,-3.2,3.2,1.2,3.6)]:
        a=(1-smooth(np.maximum(np.maximum(x0-x,x-x1),np.maximum(y0-y,y-y1))/.5))
        ramp=z0+(z1-z0)*np.clip((x-x0)/(x1-x0),0,1)-.055
        h=h*(1-a)+ramp*a
    a=1-smooth(np.maximum(np.maximum(-3.2-x,x-3.2),np.maximum(8-y,y-10.4))/.5)
    ramp=1.2+1.2*np.clip((y-8)/2.4,0,1)-.055; h=h*(1-a)+ramp*a
    # 남쪽 우회로는 완만한 경사로 각 마당을 연결한다.
    route=[(-53,-7,-.8),(-35,-7,0),(-26,-9,0),(-24,-17,.5),(-21,-29,1.2),(5,-30,1.6),(20,-23,2.6),(30,-15,3.6),(29,-8,3.6)]
    best=np.full_like(h,1e5); rz=np.zeros_like(h)
    for p,q in zip(route,route[1:]):
        dx,dy=q[0]-p[0],q[1]-p[1]; t=np.clip(((x-p[0])*dx+(y-p[1])*dy)/(dx*dx+dy*dy),0,1)
        dist=np.sqrt((x-p[0]-dx*t)**2+(y-p[1]-dy*t)**2); use=dist<best
        rz=np.where(use,p[2]+(q[2]-p[2])*t,rz); best=np.minimum(best,dist)
    a=1-smooth((best-2)/2.2); h=h*(1-a)+rz*a
    return h,best

axis=np.linspace(-63,63,253); x,y=np.meshgrid(axis,axis); h,dist=terrain(x,y)
raw=np.rint(32768+h*100/(25.6/128)).astype(np.uint16)
png(ROOT/'FireStation_253_Height.png',raw,16); raw.astype('<u2').tofile(ROOT/'FireStation_253_Height.r16')
np.save(ROOT/'height_m.npy',h)
# 월드 좌표로 정합되는 매크로 색. 세부 흙결은 엔진 머티리얼에서 별도로 반복한다.
axis=np.linspace(-63,63,2048); x,y=np.meshgrid(axis,axis); h,dist=terrain(x,y)
core=np.zeros_like(x)
for a,b,c,d in [(-33,-15,-15,11),(-17,11,-24,12),(-10,10,10,26),(15,35,-14,12)]:
    outside=np.maximum(np.maximum(a-x,x-b),np.maximum(c-y,y-d))
    outside+=.35*np.sin(x*.65+y*.25)+.25*np.cos(y*.77)
    core=np.maximum(core,1-smooth((outside+.5)/4))
paths=1-smooth((dist-1.7)/1.6); rng=np.random.default_rng(1207)
noise=.015*rng.normal(size=x.shape)+.02*np.sin(x*1.3)*np.cos(y*.9)
outer=np.array([.33,.34,.30]); yard=np.array([.60,.54,.44]); road=np.array([.54,.50,.42])
color=outer[None,None,:]*(1-core[:,:,None])+yard[None,None,:]*core[:,:,None]
color=color*(1-paths[:,:,None]*.5)+road*paths[:,:,None]*.5
color+=noise[:,:,None]
png(ROOT/'T_FS_TerrainMacro.png',np.clip(color*255,0,255).astype(np.uint8))
if '--height-only' in sys.argv: sys.exit(0)

# 승인된 불규칙 화강석 형태와 재질을 석축에도 사용한다.
sys.path.insert(0,str(QUALITY))
import types
pipeline=types.ModuleType('terrain_bake_helpers')
pipeline.__file__=str(QUALITY/'build_assets.py')
# 기존 일괄 제작기의 작업 루프를 실행하지 않고 공통 함수 정의만 재사용한다.
helper_source=(QUALITY/'build_assets.py').read_text(encoding='utf-8').split('\nargs=sys.argv')[0]
exec(compile(helper_source,pipeline.__file__,'exec'),pipeline.__dict__)
import materials
from geometry_upgrade import approved_parts

def cube(name,lo,hi,col,mat,bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=tuple((a+b)/2 for a,b in zip(lo,hi)))
    o=bpy.context.object; o.name=name; o.dimensions=tuple(b-a for a,b in zip(lo,hi))
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for c in list(o.users_collection): c.objects.unlink(o)
    col.objects.link(o)
    if mat:o.data.materials.append(mat)
    if bevel:
        m=o.modifiers.new('HandDressedEdges','BEVEL');m.width=bevel;m.segments=2
        bpy.context.view_layer.objects.active=o; bpy.ops.object.modifier_apply(modifier=m.name)
    return o

entries=[]
for ident in ['FS_RetainingLow','FS_StairFlight']:
    bpy.ops.wm.read_factory_settings(use_empty=True); materials.CACHE.clear()
    source=bpy.data.collections.new('01_SOURCE_EditParts'); bpy.context.scene.collection.children.link(source)
    stone=materials.get('stone')
    collisions=[]
    if ident=='FS_RetainingLow':
        cube('BuriedStoneCore',(0,-.28,-.15),(3,.28,1.16),source,stone,.012)
        library=approved_parts(); dg=bpy.context.evaluated_depsgraph_get()
        for original in library.objects:
            if not original.name.startswith('Fieldstone_'):continue
            base=bpy.data.meshes.new_from_object(original.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg);base.transform(original.matrix_world)
            for row in range(2):
                mesh=base.copy()
                for v in mesh.vertices:v.co.z=v.co.z/.72*.57+row*.57
                mesh.materials.clear();mesh.materials.append(stone)
                o=bpy.data.objects.new('RetainingStone_%s_%d'%(original.name,row),mesh);source.objects.link(o)
            bpy.data.meshes.remove(base)
        for o in list(library.objects):bpy.data.objects.remove(o,do_unlink=True)
        bpy.data.collections.remove(library)
        for i in range(5):cube('CopingStone_%d'%i,(i*.6+.006,-.34,1.13),((i+1)*.6-.006,.34,1.2+(.007 if i%2 else 0)),source,stone,.018)
        collision_spec=[((0,-.34,-.15),(3,.34,1.2))]
    else:
        collision_spec=[];rng=random.Random(124)
        for step in range(8):
            top=(step+1)*.15; y0=step*.3
            for j in range(7):
                a=-3+j*6/7+.005;b=-3+(j+1)*6/7-.005
                cube('DressedTread_%02d_%02d'%(step,j),(a,y0,-.1),(b,y0+.3-.003,top),source,stone,.009)
            collision_spec.append(((-3,y0,-.1),(3,y0+.3,top)))
    bpy.context.view_layer.update()
    for o in source.objects:materials.surface_attributes(o)
    copies=[];dg=bpy.context.evaluated_depsgraph_get();game=bpy.data.collections.new('EXPORT');bpy.context.scene.collection.children.link(game)
    for o in source.objects:
        m=bpy.data.meshes.new_from_object(o.evaluated_get(dg));c=bpy.data.objects.new('Export_'+o.name,m);game.objects.link(c);c.matrix_world=o.matrix_world.copy();copies.append(c)
    pipeline.select_only(copies);bpy.ops.object.join();asset=bpy.context.object;asset.name='SM_Sobanggun_'+ident
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    m=asset.modifiers.new('Triangles','TRIANGULATE');bpy.ops.object.modifier_apply(modifier=m.name)
    asset.data.uv_layers.new(name='BakeUV');asset.data.uv_layers.active=asset.data.uv_layers['BakeUV'];asset.data.uv_layers['BakeUV'].active_render=True
    pipeline.select_only([asset]);bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.003);bpy.ops.object.mode_set(mode='OBJECT')
    source.hide_viewport=True;source.hide_render=True
    out=ROOT/'assets'/ident;out.mkdir(parents=True,exist_ok=True);(out/'textures').mkdir(exist_ok=True)
    pipeline.bake(asset,out,ident,2048)
    col=bpy.data.collections.new('COLLISION');bpy.context.scene.collection.children.link(col)
    for i,(lo,hi) in enumerate(collision_spec):
        o=cube('UCX_'+asset.name+'_%02d'%i,lo,hi,col,None);o.hide_render=True;collisions.append(o)
    pipeline.select_only([asset]+collisions)
    fbx=out/(asset.name+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(fbx),use_selection=True,object_types={'MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Y',axis_up='Z',use_mesh_modifiers=True,mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False)
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(ident+'.blend')))
    entries.append({'id':ident,'fbx':str(fbx),'triangles':len(asset.data.polygons),'textures':{role:str(out/'textures'/('T_'+ident+'_'+('Normal_DX' if role=='Normal' else role)+'.png')) for role in ['BaseColor','Roughness','Normal','Metallic']}})
(ROOT/'TerrainAssets.json').write_text(json.dumps({'owner':'Sobanggun.FireStation.Terrain.V1','destination':'/Game/Assets/SobanggunEnvironment/FireStationTerrain','assets':entries},ensure_ascii=False,indent=2),encoding='utf-8')
(ROOT/'TerrainSpec.json').write_text(json.dumps({'vertices':[253,253],'scale':[50,50,25.6],'origin_cm':[-6300,-6300,0],'heightmap':str(ROOT/'FireStation_253_Height.png'),'main_ground_cm':360,'work_ground_cm':120,'crew_ground_cm':240,'arrival_ground_cm':0,'vegetation_added':False},indent=2),encoding='utf-8')
print('FIRESTATION_TERRAIN_SOURCE_COMPLETE',flush=True)
