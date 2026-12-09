"""사용자 피드백: 기존 Designer의 배치·문구를 유지하고 저장 폰트/카드 연결만 수정한다."""
from pathlib import Path
import json
import unreal

root = Path(unreal.Paths.project_dir())
card = unreal.load_asset('/Game/UI/SkillTree/WBP_SkillTreeNode')
graph = unreal.load_asset('/Game/UI/SkillTree/WBP_SkillTreeGraph')
tree = unreal.load_asset('/Game/UI/SkillTree/WBP_SkillTree')
assert card and graph and tree
before = {obj.get_name(): list(unreal.WSkillTreeAssetBuilder.describe_designer(obj)) for obj in (card, graph, tree)}
for obj in (card, graph, tree):
    assert unreal.WSkillTreeAssetBuilder.repair_designer_references(obj, card.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(obj)
    assert unreal.EditorAssetLibrary.save_loaded_asset(obj, only_if_is_dirty=False)
after = {obj.get_name(): list(unreal.WSkillTreeAssetBuilder.describe_designer(obj)) for obj in (card, graph, tree)}
(root / 'Saved/SkillTreeRework/DisplayRepair.json').write_text(
    json.dumps({'before': before, 'after': after}, ensure_ascii=False, indent=2), encoding='utf-8')
unreal.log('SkillTree display references repaired without replacing Designer hierarchy or progression data.')
