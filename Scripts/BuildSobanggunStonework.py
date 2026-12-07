"""Blender: 관청 자연석·노출 석축·계단 마감 키트. 이 파일의 main에서만 제작한다."""
import ast, bpy, bmesh, json, math, random, sys, hashlib, shutil, zlib, struct
from pathlib import Path
from mathutils import Vector
import numpy as np

P=Path('D:/MyProject/ProjectW/ProjectW')
OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
QUALITY=Path('D:/MyProject/artifacts/sobanggun-model-quality-pass-20261207/v001')
sys.path.insert(0,str(QUALITY))
from surface_helpers import Surface

def bake_helpers():
    # 일괄 작업기의 모듈 본문은 실행하지 않는다. 명시한 함수 정의만 추출한다.
    file=QUALITY/'build_assets.py';tree=ast.parse(file.read_text(encoding='utf-8'))
    names={'select_only','bounds','bake','make_studio','positive_source'}
    tree=ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in names],type_ignores=[])
    env={'bpy':bpy,'bmesh':bmesh,'np':np,'math':math,'Vector':Vector}
    exec(compile(tree,str(file),'exec'),env)
    return env

def stone_material():
    s=Surface('Stonework_WeatheredGranite')
    broad=s.noise((2.4,2.6,3.1),3);grain=s.noise((115,125,135),2)
    var=s.node('ShaderNodeAttribute');var.attribute_name='StoneVariation'
    col=s.ramp(broad,((.075,.087,.082),(.205,.215,.194)))
    col=s.mix(s.math('MULTIPLY',var.outputs['Fac'],.24),col,(.105,.115,.11))
    minerals=s.node('ShaderNodeTexVoronoi');s.link(s.position,minerals.inputs['Vector']);minerals.inputs['Scale'].default_value=130
    gray=s.node('ShaderNodeRGBToBW');s.link(minerals.outputs['Color'],gray.inputs[0])
    quartz=s.ramp(gray.outputs[0],((.028,.033,.030),(.38,.39,.35)),(.22,.77));col=s.mix(.36,col,quartz)
    dirty=s.math('MINIMUM',s.math('MAXIMUM',s.math('SUBTRACT',.26,s.z.outputs['Z']),0),.26)
    col=s.mix(dirty,col,(.048,.057,.043))
    n=s.bump(s.noise((18,20,22),3),.0038,.45);s.bump(grain,.0009,.55,n)
    return s.finish(col,s.ramp(grain,(.77,.96)))

def mortar_material():
    s=Surface('Stonework_RecessedEarthMortar');n=s.noise((50,50,50),2)
    s.bump(n,.002,.5);return s.finish(s.ramp(n,((.045,.046,.035),(.08,.079,.060))),s.ramp(n,(.92,.99)))

def orient(mesh):
    bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    if all(e.is_manifold for e in bm.edges) and bm.calc_volume(signed=True)<0:bmesh.ops.reverse_faces(bm,faces=bm.faces)
    bm.to_mesh(mesh);bm.free();mesh.update()

def part(name,verts,faces,col,mat,bevel=.012):
    mesh=bpy.data.meshes.new(name+'_Mesh');mesh.from_pydata(verts,[],faces);mesh.update();orient(mesh)
    obj=bpy.data.objects.new(name,mesh);col.objects.link(obj)
    if mat:mesh.materials.append(mat)
    if bevel:
        bpy.context.view_layer.objects.active=obj
        mod=obj.modifiers.new('WornStoneEdges','BEVEL');mod.width=bevel;mod.segments=2;mod.limit_method='ANGLE';mod.angle_limit=.35
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj

def box(name,lo,hi,col,mat,bevel=.012):
    a,b,c=lo;d,e,f=hi
    return part(name,[(a,b,c),(d,b,c),(d,e,c),(a,e,c),(a,b,f),(d,b,f),(d,e,f),(a,e,f)],[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],col,mat,bevel)

def clip_polygon(poly,n,d):
    result=[]
    for a,b in zip(poly,poly[1:]+poly[:1]):
        da=a[0]*n[0]+a[1]*n[1]-d;db=b[0]*n[0]+b[1]*n[1]-d
        if da<=0:result.append(a)
        if (da<0)!=(db<0):
            t=da/(da-db);result.append((a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t))
    return result

def cells(width,height,seed,rows=3):
    rng=random.Random(seed);count=max(2,round(width/.58));points=[]
    for j in range(rows):
        n=count+(j%2)
        for i in range(n):points.append(((i+.5+rng.uniform(-.28,.28))*width/n,(j+.5+rng.uniform(-.2,.2))*height/rows))
    polys=[]
    for i,a in enumerate(points):
        poly=[(0,0),(width,0),(width,height),(0,height)]
        for j,b in enumerate(points):
            if i==j:continue
            n=(b[0]-a[0],b[1]-a[1]);d=(b[0]*b[0]+b[1]*b[1]-a[0]*a[0]-a[1]*a[1])/2
            poly=clip_polygon(poly,n,d)
            if not poly:break
        if len(poly)<3:continue
        center=(sum(p[0] for p in poly)/len(poly),sum(p[1] for p in poly)/len(poly))
        poly=[(center[0]+(x-center[0])*.974,center[1]+(z-center[1])*.965) for x,z in poly]
        polys.append(poly)
    return polys

def stone_prism(name,poly,front,back,col,mat,axis=1,offset=0):
    # 폴리곤은 면의 수평 좌표/높이. 축을 바꿔 양 끝면도 같은 돌로 마감한다.
    verts=[];center=(sum(p[0] for p in poly)/len(poly),sum(p[1] for p in poly)/len(poly));n=len(poly)
    sign=1 if front>back else -1
    def vertex(u,z,depth):return (u,depth,z) if axis==1 else (depth,u+offset,z)
    seed=sum(ord(c) for c in name)
    for i,(u,z) in enumerate(poly):
        jitter=.007*math.sin(i*6.21+seed)
        verts.append(vertex(u+jitter,z+jitter*.65,front+.007*math.sin(seed+i*2.8)))
    for i,(u,z) in enumerate(poly):
        verts.append(vertex(center[0]+(u-center[0])*.78,center[1]+(z-center[1])*.78,front+sign*(.018+.007*math.sin(seed+i))))
    verts.append(vertex(center[0],center[1],front+sign*.035))
    for u,z in poly:verts.append(vertex(u,z,back))
    faces=[tuple(range(2*n+1,3*n+1))]
    for i in range(n):
        j=(i+1)%n
        faces.extend([(i,j,j+n,i+n),(i+n,j+n,2*n),(i,2*n+1+i,2*n+1+j,j)])
    obj=part(name,verts,faces,col,mat,.012)
    for p in obj.data.polygons:p.use_smooth=True
    # 날카로운 면 접합은 유지하면서 앞면의 작은 볼륨을 부드럽게 잇는다.
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.select_all(action='DESELECT');obj.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(48),keep_sharp_edges=True)
    return obj

def retaining(source,stone,mortar,seed=31,length=3,width=.86):
    box('RecessedMortarCore',(0,-width*.30,-.15),(length,width*.30,1.12),source,mortar,.006)
    rng=random.Random(seed)
    for sign in (-1,1):
        for i,poly in enumerate(cells(length,1.19,seed+(sign+1)*11)):
            # 돌 전면은 채움 면보다 최소 12cm 바깥에 있어야 한다.
            outer=sign*(width*.5+rng.uniform(-.012,.024));inner=sign*width*.27
            stone_prism('FieldFacing_%d_%02d'%(sign,i),poly,outer,inner,source,stone)
    for end in (0,length):
        for i,poly in enumerate(cells(width,1.19,seed+int(end*91)+7)):
            stone_prism('ClosedEnd_%s_%02d'%(end,i),poly,end+(-.012 if end==0 else .012),end+(.07 if end==0 else -.07),source,stone,0,-width/2)

def rock(source,stone,ident,dims,seed):
    rng=random.Random(seed)
    bm=bmesh.new();bmesh.ops.create_icosphere(bm,subdivisions=3,radius=1)
    for v in bm.verts:
        n=v.co.normalized();v.co*=1+.065*math.sin(n.x*4.1+seed)+.045*math.cos(n.y*4.7+n.z*4.2)+.018*math.sin(n.z*11+n.x*7)
    planes=[(Vector((0,0,1)),.80),(Vector((0,0,-1)),.56)]
    for i in range(8):
        angle=i*math.tau/8+rng.uniform(-.16,.16);normal=Vector((math.cos(angle),math.sin(angle),rng.uniform(-.6,.6))).normalized()
        planes.append((normal,rng.uniform(.77,.94)))
    for normal,d in planes:
        result=bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),dist=1e-6,plane_co=normal*d,plane_no=normal,clear_outer=True,clear_inner=False)
        edges=[g for g in result['geom_cut'] if isinstance(g,bmesh.types.BMEdge) and g.is_boundary]
        if edges:bmesh.ops.holes_fill(bm,edges=edges,sides=0)
    for axis,target in enumerate(dims):
        lo=min(v.co[axis] for v in bm.verts);hi=max(v.co[axis] for v in bm.verts)
        for v in bm.verts:v.co[axis]=(v.co[axis]-lo)/(hi-lo)*target-(target/2 if axis<2 else 0)
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bmesh.ops.subdivide_edges(bm,edges=list(bm.edges),cuts=1,use_grid_fill=True)
    bm.normal_update()
    changes=[]
    for v in bm.verts:
        p=v.co.copy();amount=.007*(math.sin(p.x*17.1+p.y*11.3)*math.cos(p.z*23.2+p.x*6.7)+.5*math.sin(p.y*37.2+p.z*31.4))
        if p.z<.025:amount=0
        changes.append((v,v.co+v.normal*amount))
    for v,p in changes:v.co=p
    mesh=bpy.data.meshes.new(ident+'_Mesh');bm.to_mesh(mesh);bm.free();orient(mesh)
    obj=bpy.data.objects.new('FracturedGranite_'+ident,mesh);source.objects.link(obj);mesh.materials.append(stone)
    bpy.context.view_layer.objects.active=obj;obj.select_set(True)
    mod=obj.modifiers.new('SoftenedFractureEdges','BEVEL');mod.width=.024 if max(dims)>2 else .011;mod.segments=2;mod.limit_method='ANGLE';mod.angle_limit=.4
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38),keep_sharp_edges=True)
    return obj

def convex_collision(asset,col):
    points=[v.co.copy() for v in asset.data.vertices];chosen=[max(points,key=lambda p:p.x)]
    for i in range(47):chosen.append(max(points,key=lambda p:min((p-q).length_squared for q in chosen)))
    bm=bmesh.new();verts=[bm.verts.new(p) for p in chosen];bmesh.ops.convex_hull(bm,input=verts,use_existing_faces=False)
    mesh=bpy.data.meshes.new('RockCollision');bm.to_mesh(mesh);bm.free();orient(mesh)
    obj=bpy.data.objects.new('UCX_'+asset.name+'_00',mesh);col.objects.link(obj);obj.hide_render=True
    return obj

SPECS=[('ENV_BoulderA','큰 화강암 A',(2.6,2.,1.9),41),('ENV_BoulderB','넓은 화강암 B',(3.4,2.3,1.65),72),('ENV_BoulderC','세로 절리 화강암 C',(2.1,1.7,2.5),93),('ENV_FieldRockA','중간 자연석 A',(1.15,.85,.78),121),('ENV_FieldRockB','낮은 자연석 B',(.8,1.2,.6),152),('ENV_RetainingA','불규칙 석축 A',None,31),('ENV_RetainingB','불규칙 석축 B',None,99),('ENV_RetainingEnd','석축 끝 마감',None,71),('ENV_Coping','석축 덮개돌',None,51),('ENV_StairCheek','계단 옆면 마감',None,65),('ENV_Landing','계단 앞뒤 참',None,74)]

def build(spec,helper):
    ident,title,dims,seed=spec;out=OUT/'assets'/ident;out.mkdir(parents=True,exist_ok=True);(out/'textures').mkdir(exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.preferences.filepaths.save_version=0
    source=bpy.data.collections.new('01_SOURCE_EditParts');bpy.context.scene.collection.children.link(source)
    stone=stone_material();mortar=mortar_material();collision_specs=[];is_rock=dims is not None
    if is_rock:rock(source,stone,ident,dims,seed)
    elif ident.startswith('ENV_Retaining'):
        retaining(source,stone,mortar,seed,.86 if ident.endswith('End') else 3,.86)
        collision_specs=[((0,-.43,-.15),(.86 if ident.endswith('End') else 3,.43,1.19))]
    elif ident=='ENV_Coping':
        rng=random.Random(seed);div=[0,.82,1.89,3]
        for i,(a,b) in enumerate(zip(div,div[1:])):
            box('CopingSlab_%d'%i,(a+.004,-.49,-.025),(b-.004,.49,.13+rng.uniform(-.005,.005)),source,stone,.022)
        collision_specs=[((0,-.49,-.025),(3,.49,.13))]
    elif ident=='ENV_StairCheek':
        # 폭 6m 계단 바깥에 놓을 낮은 난석 측벽. 디딤면을 침범하지 않는다.
        for i in range(8):
            top=(i+1)*.15+.20
            box('CheekBlock_%02d'%i,(-.27,i*.3+.004,-.14),(.27,(i+1)*.3-.004,top),source,stone,.018)
        collision_specs=[((-.27,i*.3,-.14),(.27,(i+1)*.3,(i+1)*.15+.20)) for i in range(8)]
    elif ident=='ENV_Landing':
        div=[-3,-2.05,-1.15,-.08,.95,1.87,3]
        for row in range(2):
            for i,(a,b) in enumerate(zip(div,div[1:])):box('LandingSlab_%d_%d'%(row,i),(a+.004,row*.6+.004,-.18),(b-.004,(row+1)*.6-.004,0),source,stone,.012)
        collision_specs=[((-3,0,-.18),(3,1.2,0))]
    bpy.context.view_layer.update()
    for obj in source.objects:
        seed_value=int(hashlib.sha256(obj.name.encode()).hexdigest()[:8],16)%1000
        attr=obj.data.attributes.new('StoneVariation','FLOAT','CORNER')
        for value in attr.data:value.value=(seed_value%43)/42
    audit=helper['positive_source'](source)
    assert audit['open_source_objects']==0,(ident,audit)
    dg=bpy.context.evaluated_depsgraph_get();copies=[];export=bpy.data.collections.new('EXPORT');bpy.context.scene.collection.children.link(export)
    for obj in source.objects:
        mesh=bpy.data.meshes.new_from_object(obj.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg)
        c=bpy.data.objects.new('Export_'+obj.name,mesh);export.objects.link(c);c.matrix_world=obj.matrix_world.copy();copies.append(c)
    helper['select_only'](copies);bpy.ops.object.join();asset=bpy.context.object;asset.name='SM_Sobanggun_'+ident
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    mod=asset.modifiers.new('GameTriangles','TRIANGULATE');bpy.ops.object.modifier_apply(modifier=mod.name)
    # 절리/베벨 교차점의 미세한 중복 꼭짓점과 얇은 면을 FBX 이전에 정리한다.
    # 0.1mm 이하는 실루엣에 영향이 없으며 Unreal의 축퇴면 제거와 원본을 일치시킨다.
    bm=bmesh.new();bm.from_mesh(asset.data)
    bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.0001)
    bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=.0001)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.to_mesh(asset.data);bm.free();asset.data.update()
    asset.data.uv_layers.new(name='BakeUV');asset.data.uv_layers.active=asset.data.uv_layers['BakeUV'];asset.data.uv_layers['BakeUV'].active_render=True
    helper['select_only']([asset]);bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(60),island_margin=.003);bpy.ops.object.mode_set(mode='OBJECT')
    source.hide_render=True;source.hide_viewport=True
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(ident+'_ModelingSource.blend')))
    helper['bake'](asset,out,ident,2048)
    collision=bpy.data.collections.new('COLLISION_UCX');bpy.context.scene.collection.children.link(collision);ucx=[]
    if is_rock:ucx.append(convex_collision(asset,collision))
    else:
        for i,(lo,hi) in enumerate(collision_specs):
            c=box('UCX_'+asset.name+'_%02d'%i,lo,hi,collision,None,0);c.hide_render=True;ucx.append(c)
    helper['select_only']([asset]+ucx);fbx=out/(asset.name+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(fbx),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',use_mesh_modifiers=True,mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False)
    lo,hi=helper['bounds'](asset);collision.hide_viewport=True
    studio=bpy.data.collections.new('STUDIO_NotExported');bpy.context.scene.collection.children.link(studio);helper['make_studio'](asset,studio,out)
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(ident+'.blend')))
    result={'id':ident,'name_ko':title,'triangles':len(asset.data.polygons),'dimensions_m':list(hi-lo),'bounds_min_m':list(lo),'bounds_max_m':list(hi),'collision_hulls':len(ucx),'source_audit':audit,'fbx':str(fbx),'fbx_sha256':hashlib.sha256(fbx.read_bytes()).hexdigest(),'note':'컨셉아트 대응 자연석/돌 마감. 노출 돌 면이 코어보다 바깥에 위치. 1 material atlas + UCX.','textures':{role:str(out/'textures'/('T_'+ident+'_'+('Normal_DX' if role=='Normal' else role)+'.png')) for role in ['BaseColor','Roughness','Normal','Metallic']},'blend':str(out/(ident+'.blend'))}
    (out/'report.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print('STONEWORK_ASSET_COMPLETE '+ident+' '+str(result['triangles']),flush=True)
    return result

def write_png(path,array):
    h,w=array.shape[:2];channels=1 if array.ndim==2 else array.shape[2];raw=array.astype('u1').tobytes();stride=w*channels
    def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0 if channels==1 else 2,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(b'\0'+raw[i*stride:(i+1)*stride] for i in range(h)),8))+chunk(b'IEND',b''))

def soil_maps():
    out=OUT/'soil';out.mkdir(exist_ok=True);n=1024;rng=np.random.default_rng(417)
    frequency=np.fft.fftfreq(n);fy,fx=np.meshgrid(frequency,frequency);r2=fx*fx+fy*fy
    def field(sigma):
        a=np.fft.ifft2(np.fft.fft2(rng.normal(size=(n,n)))*np.exp(-2*math.pi**2*sigma*sigma*r2)).real
        return a/max(a.std(),1e-8)
    a,b,c=field(26),field(5),field(1.2)
    heights=(a*.0007+b*.00025+c*.000035)
    du=(np.roll(heights,-1,1)-np.roll(heights,1,1))/(4/n);dv=(np.roll(heights,-1,0)-np.roll(heights,1,0))/(4/n)
    normal=np.stack([-du,dv,np.ones_like(a)],axis=-1);normal/=np.linalg.norm(normal,axis=-1)[:,:,None]
    write_png(out/'T_Stonework_SoilNormal_DX.png',np.clip((normal*.5+.5)*255,0,255))
    write_png(out/'T_Stonework_SoilRoughness.png',np.clip((.89+.025*b+.012*c)*255,0,255))
    # 마당은 흙색으로, 외곽은 어두운 토양으로. 넓은 경계는 부드럽고 불규칙하게 잇는다.
    axis=np.linspace(-63,63,2048);x,y=np.meshgrid(axis,axis);core=np.zeros_like(x)
    for aa,bb,cc,dd in [(-33,-15,-15,11),(-17,11,-24,12),(-10,10,10,26),(15,35,-14,12)]:
        d=np.maximum(np.maximum(aa-x,x-bb),np.maximum(cc-y,y-dd))+.45*np.sin(x*.7+y*.23)
        t=np.clip((d+.4)/4,0,1);core=np.maximum(core,1-t*t*(3-2*t))
    outer=np.array([.285,.30,.255]);yard=np.array([.49,.417,.322])
    color=outer[None,None,:]*(1-core[:,:,None])+yard[None,None,:]*core[:,:,None]
    mottles=(.015*np.sin(x*.47+y*.22)*np.cos(y*.53)+.008*rng.normal(size=x.shape))[:,:,None]
    color+=mottles;write_png(out/'T_Stonework_TerrainMacro.png',np.clip(color*255,0,255))

def main():
    OUT.mkdir(parents=True,exist_ok=True);before=OUT/'before';before.mkdir(exist_ok=True)
    for rel in ['Content/Level/L_Prototype_FireStation.umap','Content/Assets/SobanggunEnvironment/FireStationTerrain/Material/M_FS_Landscape.uasset','Scripts/FireStationModelLayout.json','Scripts/GenerateFireStationTerrainLayout.py']:
        path=P/rel;dest=before/rel;dest.parent.mkdir(parents=True,exist_ok=True)
        if path.exists() and not dest.exists():shutil.copy2(path,dest)
    helper=bake_helpers();args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    for spec in SPECS:
        if '--resume' in args and (OUT/'assets'/spec[0]/'report.json').exists():continue
        build(spec,helper)
    soil_maps()
    assets=[json.loads((OUT/'assets'/s[0]/'report.json').read_text(encoding='utf-8')) for s in SPECS]
    manifest={'owner':'Sobanggun.FireStation.StoneworkKit.V1','destination':'/Game/Assets/SobanggunEnvironment/StoneworkKit','master_material':'/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps','assets':assets,'soil':str(OUT/'soil')}
    (P/'Scripts/SobanggunStoneworkManifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    (OUT/'Manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print('STONEWORK_KIT_COMPLETE '+str(len(assets)),flush=True)

if __name__=='__main__':main()
