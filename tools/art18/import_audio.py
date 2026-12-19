import unreal
from pathlib import Path
root=Path('/Users/xinboonchen/Projects/pulsebreak')
for wav in sorted((root/'qa/ui17/audio/prepared').glob('*.wav')):
    task=unreal.AssetImportTask()
    task.filename=str(wav)
    task.destination_path='/Game/AudioUI17'
    task.automated=True
    task.save=True
    task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not task.imported_object_paths:
        raise RuntimeError('No imported asset: '+wav.stem)
    for path in task.imported_object_paths:
        sound=unreal.EditorAssetLibrary.load_asset(path)
        sound.set_editor_property('looping', wav.stem.startswith('stormrunner'))
        unreal.EditorAssetLibrary.save_asset(path)
    unreal.log('UI17_AUDIO_IMPORTED '+wav.stem)
unreal.SystemLibrary.quit_editor()
