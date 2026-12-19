"""Run with the Unreal PythonScript commandlet after sound.py."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve().parent
sources = sorted((root/'build/orbit21/foley').glob('*.wav'))
assert len(sources) == 7, 'Generate all Orbit cues before importing'
for wav in sources:
    task = unreal.AssetImportTask()
    task.filename = str(wav)
    task.destination_path = '/Game/Orbit'
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths, wav
    unreal.log('ORBIT_IMPORTED ' + wav.stem)
