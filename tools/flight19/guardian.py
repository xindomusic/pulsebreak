"""Blender: build the Breakwater Guardian using the existing tracked lower chassis."""
from pathlib import Path
import bpy, math, sys
root_dir = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root_dir/'assets/blender'))
import build_enemies2 as kit
from build_enemies2 import shell, plate, cyl, beam, cable

kit.H.reset_scene()
kit.COL = kit.H.collection("Breakwater")
kit.MODELS = str(root_dir/'unreal/SrcAssets/Flight')
m = kit.make_mats()
root = kit.build_boss(m)
# Replace the square head and disconnected halo with a forward cyclopean housing.
for obj in list(kit.tree(root)):
    if obj.name.startswith(('Head','Eye','Jaw','RingSeg','CrestFin','StackGlow')):
        bpy.data.objects.remove(obj,do_unlink=True)
body = bpy.data.objects.get("Body")
assert body
for side in (-1,1):
    x=side
    for i in range(3):
        # Interlocking, splayed cooling vanes on the dorsal armor.
        shell(body, 'Shroud', (x*(.86+i*.228), 2.30-i*.12, -.11-i*.09),
              (.51,.24,1.02-i*.056),m['rust_plate' if i==0 else 'steel'],(0.21,x*-.22,x*-.49),.043)
        plate(body,'Chequer',(x*(.86+i*.228),2.414-i*.12,-.08-i*.09),
              (.115,.032,.77-i*.056),m['orange'],(.21,x*-.22,x*-.49))
    # A radial outrigger with a segmented claw. Each load path returns to the shoulder.
    for z in (-1,1):
        start=(x*1.07,1.86,z*.27)
        joint=(x*1.58,1.78,z*.65)
        tip=(x*1.52,.64,z*1.20)
        beam(body,'Strut',start,joint,.125,m['steel'])
        beam(body,'Ram',joint,tip,.084,m['titanium'])
        shell(body,'Claw',(x*1.54,1.28,z*.904),(.32,.875,.33),m['rust_dark'],(-z*.45,0,x*-.08),.06)
        shell(body,'Talon',(x*1.471,.627,z*1.17),(.226,.55,.192),m['steel'],(-z*.29,0,-x*.24),.036)
        cyl(body,'Pivot',joint,(.198,.27,.198),m['gunmetal'],(0,0,math.pi/2))
        cyl(body,'Seal',(x*1.73,1.78,z*.65),(.134,.064,.134),m['orange'],(0,0,math.pi/2),verts=12)
        cyl(body,'Pin',(x*1.776,1.78,z*.65),(.077,.03,.077),m['steel'],(0,0,math.pi/2),verts=6)
        cable(body,'Line',[start,(x*1.48,2.04,z*.42),(x*1.554,1.885,z*.65)],.039,m['copper'])
    for i in range(3):
        cyl(body,'Flue',(x*.45,2.76+i*.062,-.42),(.16-i*.01,.043,.16),m['brass' if i==2 else 'steel'])
    cyl(body,'Cinder',(x*.45,2.90,-.42),(.11,.02,.11),m['glow_red'])
# Inclined concentric turbine with functional vanes and red optical core.
for radius, depth, offset, material in [(.602,.57,0,'steel'),(.543,.11,.306,'brass'),(.50,.15,.364,'dark'),
                                          (.364,.07,.443,'glow_red'),(.316,.09,.483,'gunmetal'),
                                          (.239,.08,.541,'glow_red'),(.127,.043,.596,'glow_hot')]:
    cyl(body,'Iris',(0,2.415+offset*.707,.09+offset*.707),(radius,depth,radius),m[material],(math.pi/4,0,0),verts=32)
for i in range(16):
    a=i*math.tau/16
    u,v=.448*math.sin(a),.448*math.cos(a)
    plate(body,'Fin',(u,2.741+v*.707,.416-v*.707),(.087,.102,.157),m['titanium' if i%4==0 else 'steel'],(math.pi/4,0,a))
kit.ground(root)
bpy.ops.wm.save_as_mainfile(filepath=kit.MODELS+'/Breakwater.blend')
# Batch geometry by material. Keep one independently detachable assembly per surface.
bpy.ops.object.select_all(action='DESELECT')
for ob in kit.tree(root):
    if ob.type in ('MESH','CURVE'): ob.select_set(True)
bpy.context.view_layer.objects.active=bpy.context.selected_objects[0]
bpy.ops.object.convert(target='MESH')
parts=list(bpy.context.selected_objects)
for ob in parts:
    world=ob.matrix_world.copy()
    ob.parent=None
    ob.matrix_world=world
for mat in m.values():
    group=[o for o in parts if o.active_material==mat]
    if not group: continue
    bpy.ops.object.select_all(action='DESELECT')
    for ob in group: ob.select_set(True)
    bpy.context.view_layer.objects.active=group[0]
    bpy.ops.object.join()
    parts=[o for o in parts if o not in group]
    group[0].name='Breakwater_'+mat.name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
bpy.ops.export_scene.gltf(filepath=kit.MODELS+'/Breakwater.glb',export_format='GLB',export_apply=True,export_yup=True)
print('BREAKWATER_EXPORTED')
