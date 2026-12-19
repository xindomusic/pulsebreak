# Courier "Mk-8" armor kit, modeled procedurally with Geometry Script.
#
# Every piece is a beveled hard-surface mesh authored at its joint pivot in the
# rig's component frame (X lateral: "_r" bones sit at +X, Y forward, Z up, cm,
# before the pawn's 1.5x scale). The game attaches each piece to its bone
# (MechPawn::BuildArmor), so the procedural animator drives the new armor.
# Writes /Game/HeroKit/* and Content/HeroKit/kit.txt (bone<TAB>asset path).
import os
import unreal

ROOT = "/Users/xinboonchen/Projects/pulsebreak"
ASSETS = unreal.EditorAssetLibrary
GP = unreal.GeometryScript_Primitives
GM = unreal.GeometryScript_MeshModeling
GE = unreal.GeometryScript_MeshEdits
GN = unreal.GeometryScript_Normals
MATH = unreal.MathLibrary

MAT = {
    "armor": "/Game/Mech/Ceramic",
    "plate": "/Game/Mech/WarmWhite",
    "frame": "/Game/Mech/DarkFrame",
    "gold": "/Game/Mech/Brass",
    "glow": "/Game/Mech/GlowAmber",
    "visor": "/Game/Mech/Visor",
}
LOG = []


def log(msg):
    LOG.append(msg)
    unreal.log("PB kit: " + msg)


def _set(obj, name, value):
    try:
        obj.set_editor_property(name, value)
    except Exception as e:
        log(f"set {name} failed: {e}")


def popts():
    o = unreal.GeometryScriptPrimitiveOptions()
    _set(o, "polygroup_mode", unreal.GeometryScriptPrimitivePolygroupMode.PER_FACE)
    return o


def bevel(dm, dist):
    if dist <= 0:
        return dm
    o = unreal.GeometryScriptMeshBevelOptions()
    _set(o, "bevel_distance", dist)
    try:
        _set(o, "subdivisions", 2)
    except Exception:
        pass
    GM.apply_mesh_polygroup_bevel(dm, o)
    return dm


def xf(loc=(0, 0, 0), rot=None):
    t = unreal.Transform()
    t.translation = unreal.Vector(*loc)
    if rot is not None:
        t.rotation = rot.quaternion()
    return t


ROT_SIDE = None  # profile in (Y,Z), extruded along +X
ROT_FRONT = None  # profile in (X,Z), extruded along -Y


def init_rots():
    global ROT_SIDE, ROT_FRONT
    ROT_SIDE = MATH.make_rot_from_xy(unreal.Vector(0, 1, 0), unreal.Vector(0, 0, 1))
    ROT_FRONT = MATH.make_rot_from_xy(unreal.Vector(1, 0, 0), unreal.Vector(0, 0, 1))


class Part:
    def __init__(self, name, bone, mat):
        self.name, self.bone, self.mat = name, bone, mat
        self.dm = unreal.DynamicMesh()

    def add(self, piece):
        GE.append_mesh(self.dm, piece, unreal.Transform())
        return self


def box(c, size, bev=1.5):
    dm = unreal.DynamicMesh()
    GP.append_box(dm, popts(), xf(c), size[0], size[1], size[2], 0, 0, 0, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    return bevel(dm, min(bev, min(size) * 0.3))


def ccw(pts):
    a = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        a += x1 * y2 - x2 * y1
    return pts if a > 0 else pts[::-1]


def side(profile_yz, x0, width, bev=1.5):
    """Side silhouette (y, z) extruded across X from x0 to x0 + width."""
    dm = unreal.DynamicMesh()
    pts = [unreal.Vector2D(y, z) for (y, z) in ccw(profile_yz)]
    GP.append_simple_extrude_polygon(dm, popts(), xf((x0, 0, 0), ROT_SIDE), pts, width, 0, True,
                                     unreal.GeometryScriptPrimitiveOriginMode.BASE)
    return bevel(dm, bev)


def front(profile_xz, y0, depth, bev=1.0):
    """Front silhouette (x, z) extruded backward along -Y from y0."""
    dm = unreal.DynamicMesh()
    pts = [unreal.Vector2D(x, z) for (x, z) in ccw(profile_xz)]
    GP.append_simple_extrude_polygon(dm, popts(), xf((0, y0, 0), ROT_FRONT), pts, depth, 0, True,
                                     unreal.GeometryScriptPrimitiveOriginMode.BASE)
    return bevel(dm, bev)


def capsule(c, radius, length):
    dm = unreal.DynamicMesh()
    o = unreal.GeometryScriptPrimitiveOptions()
    GP.append_capsule(dm, o, xf(c), radius, length, 4, 12, 0, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    return dm


def cyl(c, radius, height, steps=16, rot=None):
    dm = unreal.DynamicMesh()
    o = unreal.GeometryScriptPrimitiveOptions()
    GP.append_cylinder(dm, o, xf(c, rot), radius, height, steps, 0, True, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    return dm


def cone(c, r0, r1, h, rot=None):
    dm = unreal.DynamicMesh()
    o = unreal.GeometryScriptPrimitiveOptions()
    GP.append_cone(dm, o, xf(c, rot), r0, r1, h, 20, 0, True, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    return dm


def mirror_x(pts):
    return [(-x, z) for (x, z) in pts][::-1]


def build_parts():
    P = []

    def part(name, bone, mat):
        p = Part(name, bone, mat)
        P.append(p)
        return p

    # ---- pelvis (bone "body" pivots at the ground; pelvis sits at ~z 128)
    part("PelvisFrame", "body", "frame").add(box((0, 0, 126), (32, 24, 18), 2.0))
    part("PelvisBelt", "body", "armor").add(box((0, 1, 137), (44, 30, 8), 3.5)).add(box((0, 15, 124), (22, 4, 18), 1.2))
    part("PelvisSkirt", "body", "plate").add(box((0, 17.5, 121), (16, 2, 14), 0.8))
    for s, tag in ((1, "R"), (-1, "L")):
        part(f"Tasset{tag}", "body", "plate").add(box((s * 25, 0, 124), (6, 22, 22), 1.5))

    # ---- torso (pivot z 136)
    part("Abdomen", "torso", "frame").add(box((0, 0, 4), (28, 22, 14), 2.0))
    chest = [(-14, 8), (10, 6), (19, 20), (17, 38), (7, 48), (-12, 48), (-17, 28)]
    part("Chest", "torso", "armor").add(side(chest, -24, 48, 7.0))
    plate = [(3, 22), (21, 25), (23, 39), (15, 46), (3, 44)]
    part("ChestPlates", "torso", "plate").add(front(plate, 19.5, 4, 1.0)).add(front(mirror_x(plate), 19.5, 4, 1.0))
    part("CoreRing", "torso", "gold").add(cyl((0, 19.5, 32), 11.0, 4, 6, unreal.Rotator(roll=0, pitch=90, yaw=0)))
    part("Core", "torso", "glow").add(cyl((0, 21.2, 32), 8.5, 2, 6, unreal.Rotator(roll=0, pitch=90, yaw=0)))
    part("ChestTrim", "torso", "gold").add(box((0, 12.5, 9), (38, 2.5, 2.5), 0.6))
    part("Collar", "torso", "frame").add(box((0, -2, 51), (26, 22, 8), 2.0))
    # Breakup: centre seam, abdomen ribs, side vents.
    part("ChestSeam", "torso", "frame").add(box((0, 19.6, 41), (2.2, 1.6, 10), 0.3))
    ribs = part("AbsRibs", "torso", "frame")
    for k in range(3):
        ribs.add(box((0, 11.8, 1 + k * 4.2), (22 - k * 2, 1.6, 1.8), 0.3))
    for s in (1, -1):
        part(f"ChestVent{'R' if s > 0 else 'L'}", "torso", "frame").add(box((s * 24.5, 4, 26), (1.6, 14, 10), 0.3))

    # ---- head (pivot z 198)
    helm = [(-12, 0), (8, 0), (13, 8), (12, 18), (4, 26), (-10, 24), (-13, 12)]
    part("Helmet", "head", "armor").add(side(helm, -11, 22, 5.0))
    part("HelmCrest", "head", "glow").add(box((0, -1, 26.2), (3, 16, 1.6), 0.3))
    part("Visor", "head", "visor").add(box((0, 12.8, 13), (17, 2, 3.4), 0.4))
    part("Faceplate", "head", "frame").add(box((0, 9.5, 4.5), (14, 6, 8), 1.0))
    fin = [(0.5, 20), (11, 36), (13.5, 35), (3, 21)]
    part("VFin", "head", "gold").add(front(fin, 9.5, 2, 0.4)).add(front(mirror_x(fin), 9.5, 2, 0.4))

    # ---- arms (shoulder pivot (+-30, 0, 182)); "_r" bones are at +X
    for bone_side, s in (("r", 1), ("l", -1)):
        T = bone_side.upper()
        pauld = [(-18, 6), (14, 11), (22, -2), (16, -20), (-12, -22), (-20, -6)]
        x0 = 0 if s > 0 else -22
        part(f"Pauldron{T}", f"shoulder_{bone_side}", "armor").add(side(pauld, x0 - 1 * s, 23, 7.0))
        part(f"PauldronGlow{T}", f"shoulder_{bone_side}", "glow").add(box((s * 11, 2, 11.2), (16, 3, 1.4), 0.3))
        part(f"PauldronPlate{T}", f"shoulder_{bone_side}", "plate").add(box((s * 22.5, 0, -2), (2, 26, 20), 0.6))
        part(f"PauldronTrim{T}", f"shoulder_{bone_side}", "gold").add(box((s * 10, 6, 11), (22, 20, 2), 0.5))
        part(f"UpperArm{T}", f"shoulder_{bone_side}", "frame").add(capsule((s * 2, 0, -22), 5.0, 18))
        gaunt = [(-8, -2), (10, -4), (11, -31), (-7, -33)]
        part(f"Gauntlet{T}", f"elbow_{bone_side}", "armor").add(side(gaunt, -8, 16, 4.5))
        part(f"ElbowCap{T}", f"elbow_{bone_side}", "plate").add(box((0, -6, 0), (14, 8, 9), 1.5))
        part(f"Fist{T}", f"fist_{bone_side}", "frame").add(box((0, 2, -4), (12, 13, 12), 1.5))
        vents = part(f"ArmVents{T}", f"elbow_{bone_side}", "frame")
        for k in range(3):
            vents.add(box((s * 8.4, 2, -10 - k * 5), (1.4, 10, 2.2), 0.3))
        fin = [(-18, 8), (-8, 11), (-16, 26)]
        part(f"PauldronFin{T}", f"shoulder_{bone_side}", "armor").add(side(fin, s * 9 - 2, 4, 0.8))

    # ---- legs (hip pivot (+-12.5, 0, 126))
    for bone_side, s in (("r", 1), ("l", -1)):
        T = bone_side.upper()
        thigh = [(-10, -4), (12, -6), (10, -46), (-8, -44)]
        part(f"Thigh{T}", f"hip_{bone_side}", "armor").add(side(thigh, -10 + s * 1, 20, 6.0))
        part(f"ThighFrame{T}", f"hip_{bone_side}", "frame").add(capsule((0, -2, -28), 6.0, 26))
        part(f"KneeCap{T}", f"knee_{bone_side}", "plate").add(box((0, 10, 1), (16, 9, 15), 4.5))
        shin = [(-12, -4), (12, -2), (8, -50), (-14, -54)]
        part(f"Shin{T}", f"knee_{bone_side}", "armor").add(side(shin, -10, 20, 6.0))
        part(f"Calf{T}", f"knee_{bone_side}", "frame").add(box((0, -15, -26), (12, 8, 22), 1.5))
        part(f"CalfGlow{T}", f"knee_{bone_side}", "glow").add(box((0, -19.4, -26), (5, 1, 14), 0.2))
        part(f"ThighLine{T}", f"hip_{bone_side}", "frame").add(box((0, 12.2, -24), (13, 1.4, 1.6), 0.3)).add(box((0, 11.6, -32), (10, 1.4, 1.6), 0.3))
        part(f"ShinVents{T}", f"knee_{bone_side}", "frame").add(box((0, 11.4, -20), (11, 1.4, 1.8), 0.3)).add(box((0, 10.8, -25), (10, 1.4, 1.8), 0.3)).add(box((0, 10.2, -30), (9, 1.4, 1.8), 0.3))
        part(f"KneePiston{T}", f"knee_{bone_side}", "gold").add(cyl((s * 9, -6, -12), 1.6, 18, 8))
        foot = [(-12, -14), (30, -14), (30, -8), (15, 0), (-5, 4), (-12, -2)]
        part(f"Foot{T}", f"ankle_{bone_side}", "armor").add(side(foot, -9, 18, 4.5))
        part(f"Sole{T}", f"ankle_{bone_side}", "frame").add(box((0, 9, -12.8), (19, 44, 2.6), 0.6))
        part(f"Toe{T}", f"ankle_{bone_side}", "plate").add(box((0, 25, -8.5), (16, 9, 8), 1.6))

    # ---- reactor pack, shield-wings, thrusters
    part("Pack", "reactor", "frame").add(box((0, -6, -4), (40, 18, 44), 7.0))
    part("PackGlow", "reactor", "glow").add(box((0, -6, 18.4), (28, 3, 1.4), 0.3))
    part("PackPlate", "reactor", "armor").add(box((0, -15.8, -2), (32, 2, 34), 0.8))
    greeb = part("PackGreebles", "reactor", "frame")
    greeb.add(cyl((0, -17.5, 8), 2.0, 26, 10, unreal.Rotator(roll=90, pitch=0, yaw=0)))
    greeb.add(cyl((0, -17.5, -10), 2.0, 26, 10, unreal.Rotator(roll=90, pitch=0, yaw=0)))
    greeb.add(box((-10, -17.4, -2), (6, 2, 6), 0.4)).add(box((10, -17.4, -2), (6, 2, 6), 0.4))
    for s in (1, -1):
        part(f"Stack{'R' if s > 0 else 'L'}", "reactor", "frame").add(cyl((s * 12, -9, 22), 4.5, 14, 12))
        part(f"StackGlow{'R' if s > 0 else 'L'}", "reactor", "glow").add(cyl((s * 12, -9, 29.6), 3.2, 1.2, 12))
    for bone_side, s in (("r", 1), ("l", -1)):
        T = bone_side.upper()
        blade = [(0, -6), (s * 12, 4), (s * 17, 40), (s * 9, 76), (s * 2, 64)]
        if s < 0:
            blade = blade[::-1]
        part(f"Wing{T}", f"wing_{bone_side}", "armor").add(front(blade, 1.5, 4, 1.6))
        rim = [(x * 1.05, z * 1.025 - 0.6) for (x, z) in blade]
        part(f"WingRim{T}", f"wing_{bone_side}", "frame").add(front(rim, -2.0, 2, 0.5))
        part(f"WingGlow{T}", f"wing_{bone_side}", "glow").add(box((s * 9.5, 2.2, 36), (1.6, 1, 46), 0.2))
        part(f"Thruster{T}", f"thruster_{bone_side}", "frame").add(cone((0, 0, -6), 7.5, 4.5, 12, unreal.Rotator(roll=180, pitch=0, yaw=0)))
        part(f"ThrusterGlow{T}", f"thruster_{bone_side}", "glow").add(cyl((0, 0, -12.6), 6.0, 1.0, 16))
    return P


def save(p):
    path = f"/Game/HeroKit/SM_{p.name}"
    if ASSETS.does_asset_exist(path):
        ASSETS.delete_asset(path)
    so = unreal.GeometryScriptSplitNormalsOptions()
    _set(so, "split_by_opening_angle", True)
    _set(so, "opening_angle_deg", 32.0)
    GN.compute_split_normals(p.dm, so, unreal.GeometryScriptCalculateNormalsOptions())
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    for k, v in (("enable_recompute_normals", False), ("enable_recompute_tangents", True),
                 ("enable_nanite", False), ("enable_collision", False)):
        try:
            o.set_editor_property(k, v)
        except Exception:
            pass
    res = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(p.dm, path, o)
    sm = res[0] if isinstance(res, (tuple, list)) else res
    if sm is None:
        log(f"FAILED {p.name}")
        return None
    mat = ASSETS.load_asset(MAT[p.mat])
    try:
        sm.set_material(0, mat)
    except Exception as e:
        log(f"set_material {p.name}: {e}")
    ASSETS.save_asset(path)
    return path


def build():
    if not ASSETS.does_directory_exist("/Game/HeroKit"):
        ASSETS.make_directory("/Game/HeroKit")
    init_rots()
    lines = []
    parts = build_parts()
    for p in parts:
        try:
            path = save(p)
            if path:
                lines.append(f"{p.bone}\t{path}.SM_{p.name}")
        except Exception as e:
            log(f"part {p.name} error: {e}")
    out = os.path.join(ROOT, "unreal", "Content", "HeroKit", "kit.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as fh:
        fh.write("\n".join(lines) + "\n")
    log(f"built {len(lines)}/{len(parts)} parts")
    return LOG
