"""이전 이름의 호환 진입점. 현재 속성 스킬 기반 화재 구성을 사용한다."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
exec(compile((root / 'Scripts/ConfigureSkillFire.py').read_text(encoding='utf-8'), 'ConfigureSkillFire.py', 'exec'))
