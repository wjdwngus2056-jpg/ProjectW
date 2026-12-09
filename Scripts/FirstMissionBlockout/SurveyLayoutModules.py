"""기존 에셋의 실제 경계·충돌과 첫 미션의 출입 연결점을 읽는다. 에셋/맵 저장 없음."""
import json
from pathlib import Path
import unreal

ROOT = Path(unreal.Paths.project_dir())
def vec(v):
    return [round(v.x, 2), round(v.y, 2), round(v.z, 2)]

assets = {}
folders = ['/Game/Assets/SobanggunGwancheong/Mesh',
           '/Game/Assets/SobanggunBuildings/MainHallGateKit/Mesh',
           '/Game/Assets/SobanggunEnvironment/StoneworkKit/Mesh',
           '/Game/Assets/SobanggunEnvironment/FireStationTerrain/Mesh']
for folder in folders:
    for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=False):
        mesh = unreal.load_asset(path)
        if not isinstance(mesh, unreal.StaticMesh):
            continue
        bounds = mesh.get_bounding_box()
        agg = mesh.get_editor_property('body_setup').get_editor_property('agg_geom')
        assets[path] = {'min': vec(bounds.min), 'max': vec(bounds.max),
                        'hulls': len(agg.get_editor_property('convex_elems'))}
world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Level/L_FirstMission_Blockout')
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors = []
for a in editor.get_all_level_actors():
    label = a.get_actor_label()
    if not label.startswith('FM_') or 'Anchor' in label:
        continue
    center, extent = a.get_actor_bounds(False)
    row = {'label': label, 'class': a.get_class().get_path_name(), 'pos': vec(a.get_actor_location()),
           'yaw': a.get_actor_rotation().yaw, 'center': vec(center), 'extent': vec(extent)}
    children = a.get_all_child_actors(include_descendants=True)
    row['children'] = []
    for child in children:
        meshes = child.get_components_by_class(unreal.StaticMeshComponent)
        row['children'].append({'class': child.get_class().get_path_name(), 'pos': vec(child.get_actor_location()),
            'connections': [{'name': m.get_name(), 'pos': vec(m.get_world_location()),
                             'local': vec(m.get_editor_property('relative_location'))}
                            for m in meshes if any(k in m.get_name() for k in ('Entrance','DoorLeft','Steps'))]})
    actors.append(row)
(ROOT / 'Docs/FirstMissionBlockout/LayoutModuleSurvey.json').write_text(
    json.dumps({'engine':'5.8.3','assets':assets,'actors':actors},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
unreal.log('LAYOUT_MODULE_SURVEY_READY')
