import sys, pathlib, unreal
root=pathlib.Path('/Users/xinboonchen/Projects/pulsebreak')
sys.path.insert(0,str(root/'unreal/Content/Python'))
p=root/'unreal/Content/Python/setup_assets.py'; ns={'__file__':str(p)}
exec(compile(p.read_text().rsplit('\nmain()',1)[0],str(p),'exec'),ns)
for role in ('gunner','charger','bruiser','splitter','mite','boss'):
    ns['import_file'](str(root/'assets/blender/art18_enemies'/f'{role}.glb'),f'/Game/Imported/{role}')
ns['write_manifest']()
import restyle_foes
restyle_foes.run()
unreal.log('ART18_ENEMIES_COMPLETE')
unreal.SystemLibrary.quit_editor()
