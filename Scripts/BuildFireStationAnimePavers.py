"""Blender: 단순한 색면·베벨과 흙 묻은 하단을 가진 판석 다섯 종류를 제작한다."""
import bpy,bmesh,random,math,json,hashlib
from pathlib import Path
OUT=Path('D:/MyProject/artifacts/sobanggun-anime-terraces-20261207/v001')

def mesh_object(name,vertices,faces):
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(vertices,[],faces);mesh.update();obj=bpy.data.objects.new(name,mesh);bpy.context.scene.collection.objects.link(obj)
    bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(mesh);bm.free();return obj

def main():
    assets=[]
    for index,(width,depth) in enumerate([(1.10,.86),(1.02,.91),(1.16,.80),(1.08,.88),(1.13,.85)],1):
        ident='AN_Paver'+str(index);folder=OUT/'assets'/ident;folder.mkdir(parents=True,exist_ok=True);bpy.ops.wm.read_factory_settings(use_empty=True);bpy.context.preferences.filepaths.save_version=0;rng=random.Random(712+index)
        ring=[(-.5,-.28),(-.34,-.5),(.29,-.5),(.5,-.31),(.5,.29),(.31,.5),(-.30,.5),(-.5,.27)]
        ring=[((x+rng.uniform(-.035,.035))*width,(y+rng.uniform(-.035,.035))*depth) for x,y in ring];n=len(ring)
        vertices=[(x*.97,y*.97,-.035) for x,y in ring]+[(x,y,.125+rng.uniform(-.006,.006)) for x,y in ring]+[(0,0,.131)]
        faces=[tuple(reversed(range(n)))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]+[(n+i,n+(i+1)%n,2*n) for i in range(n)]
        obj=mesh_object('SM_Sobanggun_'+ident,vertices,faces);bpy.context.view_layer.objects.active=obj;obj.select_set(True)
        color=obj.data.color_attributes.new(name='Color',type='FLOAT_COLOR',domain='CORNER');obj.data.color_attributes.active_color=color
        for p in obj.data.polygons:
            variation=rng.uniform(.96,1.025)
            for li in p.loop_indices:
                z=obj.data.vertices[obj.data.loops[li].vertex_index].co.z;color.data[li].color=(variation,variation,variation,1) if z>0 else (.72,.68,.59,1)
        mod=obj.modifiers.new('SoftCutEdges','BEVEL');mod.width=.016;mod.segments=1;mod.limit_method='ANGLE';mod.angle_limit=.3;bpy.ops.object.modifier_apply(modifier=mod.name)
        mod=obj.modifiers.new('GameTriangles','TRIANGULATE');bpy.ops.object.modifier_apply(modifier=mod.name)
        obj.data.uv_layers.new(name='UVMap');bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=1.0,island_margin=.02);bpy.ops.object.mode_set(mode='OBJECT')
        mat=bpy.data.materials.new('StylizedGranite');mat.diffuse_color=(.105,.112,.103,1);mat.use_nodes=True;bsdf=mat.node_tree.nodes.get('Principled BSDF');vc=mat.node_tree.nodes.new('ShaderNodeVertexColor');vc.layer_name='Color';multiply=mat.node_tree.nodes.new('ShaderNodeMixRGB');multiply.blend_type='MULTIPLY';multiply.inputs[0].default_value=1;multiply.inputs[2].default_value=(.105,.112,.103,1);mat.node_tree.links.new(vc.outputs['Color'],multiply.inputs[1]);mat.node_tree.links.new(multiply.outputs[0],bsdf.inputs['Base Color']);bsdf.inputs['Roughness'].default_value=.88;obj.data.materials.append(mat)
        # 윗면 높이가 13cm인 판석. 레벨에서는 8cm 묻어 약 5cm만 드러낸다.
        collision=mesh_object('UCX_'+obj.name+'_00',vertices[:2*n],[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]);collision.hide_render=True
        bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);collision.select_set(True);bpy.context.view_layer.objects.active=obj
        fbx=folder/(obj.name+'.fbx');bpy.ops.export_scene.fbx(filepath=str(fbx),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',use_mesh_modifiers=True,mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False)
        collision.hide_viewport=True;bpy.ops.wm.save_as_mainfile(filepath=str(folder/(ident+'.blend')))
        bm=bmesh.new();bm.from_mesh(obj.data);assert all(e.is_manifold for e in bm.edges);assert bm.calc_volume()>0;bm.free()
        assets.append({'id':ident,'fbx':str(fbx),'blend':str(folder/(ident+'.blend')),'triangles':len(obj.data.polygons),'collision_hulls':1,'fbx_sha256':hashlib.sha256(fbx.read_bytes()).hexdigest()});print('ANIME_PAVER_READY',ident,len(obj.data.polygons),flush=True)
    (OUT/'Pavers.json').write_text(json.dumps({'assets':assets,'vertex_colors':True,'style':'large clean planes; soft edges; no mineral noise'},indent=2),encoding='utf-8')
if __name__=='__main__':main()
