"""캡처 검토 후 버튼 문구가 두 줄로 꺾이지 않도록 저장 Designer만 보정한다."""
import unreal

for path, name in [('/Game/UI/Rewards/WBP_RuneRewardCard', 'ChooseButtonLabel'),
                   ('/Game/UI/Rewards/WBP_RuneReward', 'CloseButtonLabel')]:
    bp = unreal.load_asset(path)
    label = unreal.EditorUtilityLibrary.find_source_widget_by_name(bp, name)
    assert label
    bp.modify()
    label.set_auto_wrap_text(False)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)
unreal.log('ELITE_REWARD_BUTTONS_SINGLE_LINE')
