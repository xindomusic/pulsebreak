"""Import prepared music and full resolution menu paintings into the cooked game."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve().parent
for folder, names, suffix in [('build/flight19-audio', ['first_light','cloud_racer'], '.wav'),
                               ('unreal/SrcAssets/Flight', ['Kestrel','Modules'], '.png')]:
    for name in names:
        task = unreal.AssetImportTask()
        task.filename = str(root/folder/(name+suffix))
        task.destination_path = '/Game/Flight'
        task.automated = task.save = task.replace_existing = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        assert task.imported_object_paths, name
        for path in task.imported_object_paths:
            asset = unreal.EditorAssetLibrary.load_asset(path)
            if suffix == '.wav':
                asset.set_editor_property('looping', True)
            else:
                asset.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
                asset.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
                asset.set_editor_property('srgb', True)
                asset.set_editor_property('never_stream', True)
            unreal.EditorAssetLibrary.save_asset(path, False)
            unreal.log('FLIGHT_IMPORTED '+path)
unreal.log('FLIGHT_MEDIA_COMPLETE')
unreal.SystemLibrary.quit_editor()
