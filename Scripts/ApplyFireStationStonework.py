"""현재 건물/기능 액터를 보존하며 소유 태그의 석재와 Landscape 표면만 적용한다."""
import unreal,json,hashlib
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')

def apply_stonework():
    layout=json.loads((P/'Scripts/FireStationModelLayout.json').read_text(encoding='utf-8'))
    plan=json.loads((P/'Scripts/FireStationStoneworkLayout.json').read_text(encoding='utf-8'))
    editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not world or world.get_name()!='L_Prototype_FireStation':world=unreal.EditorLoadingAndSavingUtils.load_map(layout['map'])
    actors=list(editor.get_all_level_actors());by_label={a.get_actor_label():a for a in actors}
    land=by_label[layout['landscape']['label']];assert land.get_class().get_name()=='Landscape'
    def pose(actor):
        p=actor.get_actor_location();r=actor.get_actor_rotation();s=actor.get_actor_scale3d()
        return [p.x,p.y,p.z,r.pitch,r.yaw,r.roll,s.x,s.y,s.z]
    before={a.get_name():{'class':a.get_class().get_path_name(),'pose':pose(a)} for a in actors}
    functions={}
    for cls,keys in [(unreal.WMissionPanel,['mission_id','interaction_distance']),(unreal.WPortal,['destination_level','use_selected_mission','interaction_distance'])]:
        found=[a for a in actors if isinstance(a,cls)];assert len(found)==1
        functions[found[0].get_name()]={k:str(found[0].get_editor_property(k)) for k in keys}
    game_mode=world.get_world_settings().get_editor_property('default_game_mode')
    assets={path:unreal.load_asset(path) for path in set(plan['replacements'].values())|{i['asset'] for i in plan['items']}}
    assert all(assets.values())
    ignore=[a for a in actors if a!=land]
    def ground_z(x,y):
        def touches(z):return unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,5000),unreal.Vector(x,y,z),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignore,unreal.DrawDebugTrace.NONE,True) is not None
        low,high=-1000.,3000.;assert touches(low) and not touches(high),(x,y)
        for _ in range(14):
            mid=(low+high)/2
            if touches(mid):low=mid
            else:high=mid
        return (low+high)/2
    # 새 바위가 다른 바위의 지면 질의에 섞이지 않게 생성 전에 실제 Landscape를 샘플한다.
    snapped={i['label']:ground_z(i['location'][0],i['location'][1])-i['embed_cm'] for i in plan['items'] if i.get('snap_to_landscape')}
    for item in layout['items']:
        if item['label'] in plan['replacements']:
            actor=by_label[item['label']];assert layout['owner_tag'] in [str(t) for t in actor.tags]
            item['asset']=plan['replacements'][item['label']];actor.static_mesh_component.set_static_mesh(assets[item['asset']])
    created=[]
    current_items={i['label']:i for i in layout['items']}
    for raw in plan['items']:
        item={k:v for k,v in raw.items() if k not in ('snap_to_landscape','embed_cm')}
        item['location']=list(item['location'])
        if item['label'] in snapped:item['location'][2]=snapped[item['label']]
        actor=by_label.get(item['label'])
        if actor:assert plan['owner'] in [str(t) for t in actor.tags]
        else:
            actor=editor.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*item['location']));actor.set_actor_label(item['label']);created.append(actor.get_name())
        actor.tags=[unreal.Name(layout['owner_tag']),unreal.Name(plan['owner'])];actor.set_folder_path(item['folder'])
        actor.set_actor_location(unreal.Vector(*item['location']),False,False)
        pitch,yaw,roll=item['rotation'];actor.set_actor_rotation(unreal.Rotator(pitch=pitch,yaw=yaw,roll=roll),False);actor.set_actor_scale3d(unreal.Vector(*item['scale']))
        component=actor.static_mesh_component;component.set_static_mesh(assets[item['asset']]);component.set_mobility(unreal.ComponentMobility.STATIC)
        component.set_collision_profile_name('BlockAll');component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE)
        current_items[item['label']]=item
    layout['items']=list(current_items.values());layout['stonework_kit']='Sobanggun.FireStation.StoneworkKit.V1'

    # 반복 무늬가 있던 임시 바닥 법선을 연속적인 흙 법선으로 교체한다. 높이 데이터는 보존한다.
    root='/Game/Assets/SobanggunEnvironment/StoneworkKit/Texture/'
    macro=unreal.load_asset(root+'T_Stonework_TerrainMacro');normal=unreal.load_asset(root+'T_Stonework_SoilNormal_DX');rough=unreal.load_asset(root+'T_Stonework_SoilRoughness')
    assert macro and normal and rough
    mat=unreal.load_asset(plan['landscape_material']);assert unreal.EditorAssetLibrary.get_metadata_tag(mat,'SobanggunImportOwner')=='Sobanggun.FireStation.Terrain.V1'
    M=unreal.MaterialEditingLibrary;M.delete_all_material_expressions(mat)
    def node(cls,x,y,**props):
        n=M.create_material_expression(mat,cls,x,y)
        for k,v in props.items():n.set_editor_property(k,v)
        return n
    def link(a,b,pin=''):assert M.connect_material_expressions(a,'',b,pin)
    wp=node(unreal.MaterialExpressionWorldPosition,-1000,0);xy=node(unreal.MaterialExpressionComponentMask,-820,0,r=True,g=True,b=False,a=False);link(wp,xy)
    div=node(unreal.MaterialExpressionDivide,-640,0,const_b=12600);link(xy,div,'A');offset=node(unreal.MaterialExpressionAdd,-440,0,const_b=.5);link(div,offset,'A')
    tex=node(unreal.MaterialExpressionTextureSample,-200,0,texture=macro,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR);link(offset,tex,'UVs');M.connect_material_property(tex,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    uv=node(unreal.MaterialExpressionDivide,-650,300,const_b=200);link(xy,uv,'A')
    n=node(unreal.MaterialExpressionTextureSample,-420,300,texture=normal,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL);link(uv,n,'UVs');M.connect_material_property(n,'RGB',unreal.MaterialProperty.MP_NORMAL)
    r=node(unreal.MaterialExpressionTextureSample,-200,550,texture=rough,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS);link(uv,r,'UVs');M.connect_material_property(r,'R',unreal.MaterialProperty.MP_ROUGHNESS)
    M.recompile_material(mat);unreal.EditorAssetLibrary.save_loaded_asset(mat)
    after={a.get_name():a for a in editor.get_all_level_actors()}
    for name,state in before.items():
        assert name in after and after[name].get_class().get_path_name()==state['class'],name
        assert max(abs(a-b) for a,b in zip(pose(after[name]),state['pose']))<.001,(name,'기존 배치를 보존해야 합니다')
    for name,values in functions.items():
        for key,value in values.items():assert str(after[name].get_editor_property(key))==value,(name,key)
    assert world.get_world_settings().get_editor_property('default_game_mode')==game_mode
    assert len(land.get_components_by_class(unreal.LandscapeComponent))==16
    assert unreal.EditorLoadingAndSavingUtils.save_map(world,layout['map'])
    (P/'Scripts/FireStationModelLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
    (OUT/'AppliedLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
    report={'pass':True,'map':layout['map'],'replaced_stonework':len(plan['replacements']),'new_actors':len(created),'natural_rocks':len(snapped),'all_existing_actor_poses_preserved':True,'functional_settings_preserved':functions,'landscape_heights_unchanged':True,'snapped_ground_locations':snapped,'game_mode':game_mode.get_path_name(),'vegetation_added':False}
    (OUT/'PlacementReport.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');unreal.log('STONEWORK_LEVEL_APPLIED')
    return report
if __name__=='__main__':apply_stonework()
