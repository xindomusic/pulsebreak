from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve().parent
for wav in sorted((root/'build/motion20/foley').glob('*.wav')):
    if unreal.EditorAssetLibrary.does_asset_exist('/Game/Motion/'+wav.stem):
        continue
    task=unreal.AssetImportTask()
    task.filename=str(wav)
    task.destination_path='/Game/Motion'
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.imported_object_paths, wav
    unreal.log('MOTION_IMPORTED '+wav.stem)
unreal.SystemLibrary.quit_editor()
