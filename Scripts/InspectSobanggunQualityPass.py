"""새 Unreal 실행에서 저장된 57종과 레벨 참조를 읽고 실제 적용 화면을 촬영한다."""
import unreal,json,runpy
from pathlib import Path

PROJECT=Path(unreal.Paths.project_dir()).resolve()
OUT=Path('D:/MyProject/artifacts/sobanggun-quality-reimport-20261207/v001')
LIB=unreal.EditorAssetLibrary; MATS=unreal.MaterialEditingLibrary
unreal.SystemLibrary.execute_console_command(None,'r.TextureStreaming 0')
master=unreal.load_asset('/Game/Assets/SobanggunGwancheong/Material/M_SobanggunProps')
results=[]
for name in ('SobanggunPropsManifest.json','SobanggunSideWingManifest.json','SobanggunGovernmentManifest.json'):
    manifest=json.loads((PROJECT/'Scripts'/name).read_text(encoding='utf-8')); root=manifest['destination']
    for item in manifest['assets']:
        ident=item['id']; mesh=unreal.load_asset(root+'/Mesh/SM_Sobanggun_'+ident)
        instance=unreal.load_asset(root+'/Material/MI_Sobanggun_'+ident)
        assert mesh.get_num_triangles(0)==item['triangles'],ident
        assert len(mesh.get_editor_property('static_materials'))==1 and mesh.get_material(0)==instance,ident
        assert instance.get_editor_property('parent')==master,ident
        assert LIB.get_metadata_tag(mesh,'SourceFBXSHA256')==item['fbx_sha256'],ident
        assert LIB.get_metadata_tag(mesh,'SobanggunQualityPass')=='20261207.V1',ident
        assert mesh.get_num_tex_coords(0)>=2,ident
        texture_results={}
        for role in item['textures']:
            texture=unreal.load_asset(root+'/Texture/T_Sobanggun_'+ident+'_'+role)
            assert MATS.get_material_instance_texture_parameter_value(instance,role+'Texture')==texture,(ident,role)
            assert texture.get_editor_property('srgb')==(role in ('BaseColor','Emissive')),(ident,role)
            if role=='Normal':
                assert texture.get_editor_property('compression_settings')==unreal.TextureCompressionSettings.TC_NORMALMAP
                assert not texture.get_editor_property('flip_green_channel')
            elif role in ('Roughness','Metallic'):
                assert texture.get_editor_property('compression_settings')==unreal.TextureCompressionSettings.TC_MASKS
            texture_results[role]=texture.get_path_name()
        for parameter,value in [('UseMetallicMask',1.0 if 'Metallic' in item['textures'] else 0),('EmissiveStrength',1.0 if 'Emissive' in item['textures'] else 0)]:
            assert abs(MATS.get_material_instance_scalar_parameter_value(instance,parameter)-value)<1e-4,(ident,parameter)
        results.append({'id':ident,'pass':True,'triangles':item['triangles'],'uv_channels':mesh.get_num_tex_coords(0),'textures':texture_results})
assert len(results)==57
runpy.run_path(str(PROJECT/'Scripts/InspectFireStationModels.py'),run_name='__main__')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
capture=editor.spawn_actor_from_class(unreal.SceneCapture2D,unreal.Vector(-4200,-3800,3500))
component=capture.get_component_by_class(unreal.SceneCaptureComponent2D)
component.set_editor_property('capture_every_frame',False); component.set_editor_property('capture_on_movement',False)
component.set_editor_property('capture_source',unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
settings=component.get_editor_property('post_process_settings')
for k,v in {'override_auto_exposure_method':True,'auto_exposure_method':unreal.AutoExposureMethod.AEM_MANUAL,
    'override_auto_exposure_apply_physical_camera_exposure':True,'auto_exposure_apply_physical_camera_exposure':False,
    'override_auto_exposure_bias':True,'auto_exposure_bias':1.0}.items(): settings.set_editor_property(k,v)
component.set_editor_property('post_process_settings',settings)
target=unreal.RenderingLibrary.create_render_target2d(world,1800,1200,unreal.TextureRenderTargetFormat.RTF_RGBA8)
component.set_editor_property('texture_target',target)
unreal.SystemLibrary.execute_console_command(world,'Editor.AsyncAssetCompilationFinishAll')
views=[('overview',(-4200,-3800,3500),(100,0,240),True,6500),('courtyard',(-1000,-550,330),(1100,0,230),False,82)]
for name,eye,focus,ortho,value in views:
    component.set_editor_property('projection_type',unreal.CameraProjectionMode.ORTHOGRAPHIC if ortho else unreal.CameraProjectionMode.PERSPECTIVE)
    component.set_editor_property('ortho_width' if ortho else 'fov_angle',float(value))
    capture.set_actor_location(unreal.Vector(*eye),False,False)
    capture.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*eye),unreal.Vector(*focus)),False)
    component.capture_scene()
    unreal.RenderingLibrary.export_render_target(world,target,str(OUT),'FireStation-quality-'+name+'.png')
editor.destroy_actor(capture)
report={'pass':True,'mesh_count':57,'map':'/Game/Level/L_Prototype_FireStation','saved_level_layout_verified':True,
        'capture_world_saved':False,'automated_gameplay_test':False,'assets':results}
(OUT/'Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
(PROJECT/'Saved/SobanggunQualityReimport/Verification.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
unreal.log('QUALITY_SAVED_ASSETS_AND_LEVEL_VERIFIED 57')
