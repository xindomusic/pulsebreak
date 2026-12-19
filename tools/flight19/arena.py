"""Apply the flight deck pass to the existing map without rebuilding unrelated assets."""
import unreal, sys, math
from pathlib import Path

root = Path(unreal.Paths.project_dir()).resolve().parent
src = root/'unreal/Content/Python'
sys.path.insert(0,str(src))
p = src/'setup_assets.py'
api = {'__file__':str(p)}
exec(compile(p.read_text().rsplit('\nmain()',1)[0],str(p),'exec'),api)
import restyle_foes
assets = unreal.EditorAssetLibrary
api['import_file'](str(root/'unreal/SrcAssets/Flight/Breakwater.glb'),'/Game/Flight/Guardian')
meshes = []
for path in assets.list_assets('/Game/Flight/Guardian',recursive=True):
    ob = assets.load_asset(path)
    if isinstance(ob,unreal.StaticMesh):
        meshes.append('boss\t'+path)
    elif isinstance(ob,unreal.MaterialInstanceConstant):
        name=ob.get_name()
        spec=restyle_foes.FOE.get(name)
        if name=='RustPlate': spec=((.49,.048,.021),.38,.12,None,0)
        if name=='RustDark': spec=((.12,.027,.021),.48,.24,None,0)
        if name=='GlowRed': spec=((.1,.001,0),.38,0,(1,.025,.005),7)
        if spec: restyle_foes._rebuild(path.split('.')[0],*spec)
assert len(meshes)>=10, meshes
manifest=root/'unreal/Content/Imported/manifest.txt'
lines=[line for line in manifest.read_text().splitlines() if not line.startswith('boss\t')]
manifest.write_text('\n'.join(sorted(lines+meshes))+'\n')
api['make_deck_material']()
editor=unreal.EditorLevelLibrary
editor.load_level('/Game/Arena')
for a in editor.get_all_level_actors():
    label=a.get_actor_label()
    if label.startswith('Flight19_') or label.startswith('RingCore') or label.startswith('RingInner'):
        editor.destroy_actor(a)
    elif label.startswith(('RingTick','CapCore','CapCoil','Chevron')):
        a.static_mesh_component.set_material(0,assets.load_asset('/Game/Materials/M_Brass'))
    elif isinstance(a,unreal.PointLight):
        lc=a.light_component
        z=a.get_actor_location().z
        lc.set_editor_property('intensity', 36. if z<400 else 1250.)
    elif isinstance(a,unreal.PostProcessVolume):
        pp=a.settings
        for k,v in [('bloom_intensity',.26),('scene_fringe_intensity',0.),('film_grain_intensity',.02),('vignette_intensity',.36)]:
            pp.set_editor_property('override_'+k,True)
            pp.set_editor_property(k,v)
        a.set_editor_property('settings',pp)

def piece(shape,center,scale,material,yaw=0):
    global seq
    seq+=1
    api['spawn'](shape,'Flight19_'+str(seq),unreal.Vector(*center),unreal.Vector(*scale),
                 assets.load_asset('/Game/Materials/M_'+material),api['rot'](yaw=yaw),False)
seq=0
for x in (-1000,1000):
    for y in (-700,700):
        # Recessed radial fan, ceramic clamps, heat sinks outside the central hub.
        for z,d,h,mat in [(215,2.20,.065,'Brass'),(220,2.06,.07,'Concrete'),(224,.84,.11,'Gunmetal'),(232,.42,.055,'GlowDim')]:
            piece('Cylinder',(x,y,z),(d,d,h),mat)
        for i in range(12):
            a=i*math.pi/6
            def offset(r,z): return x+r*math.cos(a),y+r*math.sin(a),z
            piece('Cube',offset(68,225),(.56,.15,.065),'Brass',i*30+28)
            if i%3==0:
                piece('Cube',offset(116,126),(.32,.54,1.86),'Rust',i*30)
                piece('Cube',offset(116,222),(.46,.52,.105),'Gunmetal',i*30)
                piece('Cube',offset(118,229),(.105,.32,.04),'GlowDim',i*30)
assert editor.save_current_level()
unreal.log(f'FLIGHT_DECK_COMPLETE {len(meshes)} meshes {seq} details')
unreal.SystemLibrary.quit_editor()
