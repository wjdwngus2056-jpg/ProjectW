"""화염 에셋만 갱신한다. 맵·모델·원본 표면·게임 판정 설정은 수정하지 않는다."""
from pathlib import Path
import sys
import unreal

root = Path(unreal.Paths.project_dir())
sys.path.insert(0, str(root / 'Scripts'))
from FireParticleMaterials import configure

flame, smoke, ember = configure()
system = unreal.load_asset('/Game/Actors/Fire/VFX/NS_FireLoop')
effect_type = unreal.load_asset('/Game/Actors/Fire/VFX/NET_Fire')
assert system and effect_type
assert unreal.WFireAssetBuilder.build_fire_system(system, flame, smoke, ember, effect_type)
for obj in [effect_type, system]:
    unreal.EditorAssetLibrary.set_metadata_tag(obj, 'FirePresentationVersion', '3')
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)
unreal.log('FIRE_FLAMES_V3 ' + unreal.WFireAssetBuilder.describe_fire_system(system))
