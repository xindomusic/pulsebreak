import sys, unreal
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve().parent
sys.path.insert(0,str(root/'unreal/Content/Python'))
import hero_kit_mk9
hero_kit_mk9.build()
unreal.log('ART18_IMPORT_COMPLETE')
unreal.SystemLibrary.quit_editor()
