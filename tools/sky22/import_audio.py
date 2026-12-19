"""Run the UE PythonScript commandlet after prepare.py."""
from pathlib import Path
import unreal as u

root=Path(u.Paths.project_dir()).resolve().parent
assets=u.EditorAssetLibrary
for bank in ('SkyMusic','SkyFX'):
    for wav in sorted((root/'build/sky22'/bank).glob('*.wav')):
        if bank=='SkyMusic' and u.EditorAssetLibrary.does_asset_exist('/Game/'+bank+'/'+wav.stem):
            continue
        task=u.AssetImportTask()
        task.filename=str(wav)
        task.destination_path='/Game/'+bank
        task.automated=task.save=task.replace_existing=True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        assert task.imported_object_paths, wav
        path=task.imported_object_paths[0]
        obj=assets.load_asset(path)
        obj.set_editor_property('looping',bank=='SkyMusic')
        obj.set_editor_property('compression_quality',92)
        assets.save_asset(path,False)
        u.log('SKY_AUDIO '+path)
