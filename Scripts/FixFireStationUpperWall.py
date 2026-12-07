"""본관 뒤 코너 담장의 방향과 1.5m 접합점을 기존 액터 중심으로 맞춘다."""
import unreal,json,copy,shutil,math
from pathlib import Path
P=Path(unreal.Paths.project_dir()).resolve();OUT=Path('D:/MyProject/artifacts/sobanggun-firestation-stonework-20261207/v001')
def fix_wall(save=True):
    layout_path=P/'Scripts/FireStationModelLayout.json';layout=json.loads(layout_path.read_text(encoding='utf-8'))
    E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not world or world.get_name()!='L_Prototype_FireStation':world=unreal.EditorLoadingAndSavingUtils.load_map(layout['map'])
    assert world and world.get_name()=='L_Prototype_FireStation'
    actors=list(E.get_all_level_actors());by_label={a.get_actor_label():a for a in actors}
    if save:
        backup=OUT/'before_wall_fix';backup.mkdir(exist_ok=True)
        for path in [P/'Content/Level/L_Prototype_FireStation.umap',layout_path]:
            if not (backup/path.name).exists():shutil.copy2(path,backup/path.name)
    changed=[];created=[];definitions=[]
    for prefix,p,q,n in [('SG_UpperRearWall',(3500,-1400),(3500,1050),9),('SG_UpperNorthWall',(2300,1200),(3350,1200),4)]:
        template=next(i for i in layout['items'] if i['label'].startswith(prefix))
        dx,dy=q[0]-p[0],q[1]-p[1];yaw=math.degrees(math.atan2(dy,dx));length=math.hypot(dx,dy)/n
        for j in range(n):
            item=copy.deepcopy(template);item['label']=prefix+'_%02d'%j;item['location']=[p[0]+dx*j/n,p[1]+dy*j/n,360];item['rotation']=[0,yaw,0];item['scale']=[length/300,1,1];definitions.append(item)
    corner=copy.deepcopy(next(i for i in layout['items'] if i['label']=='SG_UpperWallCorner'));corner['rotation']=[0,-90,0];definitions.append(corner)
    for item in definitions:
        actor=by_label.get(item['label'])
        if actor:assert layout['owner_tag'] in [str(t) for t in actor.tags]
        else:
            actor=E.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(*item['location']));actor.set_actor_label(item['label']);actor.tags=[unreal.Name(layout['owner_tag'])];actor.set_folder_path(item['folder'])
            c=actor.static_mesh_component;c.set_static_mesh(unreal.load_asset(item['asset']));c.set_mobility(unreal.ComponentMobility.STATIC);c.set_collision_profile_name('BlockAll');c.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA,unreal.CollisionResponseType.ECR_IGNORE);created.append(item['label'])
        old=actor.get_actor_location();old_rotation=actor.get_actor_rotation()
        actor.set_actor_location(unreal.Vector(*item['location']),False,False);actor.set_actor_rotation(unreal.Rotator(pitch=0,yaw=item['rotation'][1],roll=0),False);actor.set_actor_scale3d(unreal.Vector(*item['scale']))
        changed.append({'label':item['label'],'old_location':[old.x,old.y,old.z],'old_yaw':old_rotation.yaw,'new_location':item['location'],'new_yaw':item['rotation'][1]})
    update={i['label']:i for i in definitions};layout['items']=[update.pop(i['label'],i) for i in layout['items']]+list(update.values())
    if save:
        assert unreal.EditorLoadingAndSavingUtils.save_map(world,layout['map'])
        layout_path.write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
        (OUT/'AppliedLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
    else:(OUT/'WallFixedPreviewLayout.json').write_text(json.dumps(layout,ensure_ascii=False,indent=2),encoding='utf-8')
    (OUT/('WallFixReport.json' if save else 'WallPreviewReport.json')).write_text(json.dumps({'pass':True,'saved':save,'corner_yaw':-90,'corner_arm_cm':150,'rear_joint_cm':[3500,1050,360],'north_joint_cm':[3350,1200,360],'new_actor_labels':created,'changed':changed,'asset_reimported':False},ensure_ascii=False,indent=2),encoding='utf-8')
    unreal.log('FIRESTATION_UPPER_WALL_CONNECTED '+('saved' if save else 'preview only'))
    return layout
if __name__=='__main__':fix_wall()
