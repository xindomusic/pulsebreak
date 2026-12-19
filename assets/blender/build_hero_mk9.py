# Courier Mk-9 "Stormrunner" — hero model for Pulsebreak UE.
#
# Run headless:  Blender -b --python build_hero_mk9.py -- [render] [export] [pose=run]
#
# Builds the armor on the real Courier rig (unreal/SrcAssets/courier_rigged.blend):
# every piece is a lofted, beveled hard-surface shape parented to its bone. Bakes
# vertex-colour AO (R) and inverted edge mask (G) used by the UE hero materials,
# renders a review sheet, and exports one JSON mesh per bone in UE component space
# (x, -y, z, cm, relative to the bone head) for unreal/Content/Python/hero_kit_mk9.py.
import bpy, bmesh, math, os, sys, json
from mathutils import Vector, Matrix

ROOT = "/Users/xinboonchen/Projects/pulsebreak"
RIG_BLEND = f"{ROOT}/unreal/SrcAssets/courier_rigged.blend"
OUT = f"{ROOT}/assets/blender/mk9"
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
os.makedirs(f"{OUT}/export", exist_ok=True)

bpy.ops.wm.open_mainfile(filepath=RIG_BLEND)
RIG = bpy.data.objects["CourierRig"]
for ob in list(bpy.data.objects):
    if ob != RIG:
        bpy.data.objects.remove(ob, do_unlink=True)
RIG.hide_render = True
RIG.animation_data_clear()
for pb in RIG.pose.bones:
    pb.matrix_basis = Matrix.Identity(4)
RIG.data.pose_position = "REST"
COLL = bpy.context.scene.collection
CUT = bpy.data.collections.new("Cutters")
COLL.children.link(CUT)
CUT.hide_render = True
CUT.hide_viewport = True
rad = math.radians

# ---------------------------------------------------------------- materials
# name: (base, roughness, metallic, edge tint, emissive strength)
MAT_SPEC = {
    "signal": ((0.75, 0.044, 0.015), 0.34, 0, (0.85, 0.21, 0.06), 0),
    "armor": ((0.62, 0.66, 0.68), 0.42, 0.0, (0.74, 0.77, 0.78), 0),
    "plate": ((0.018, 0.035, 0.075), 0.38, 0.0, (0.08, 0.12, 0.18), 0),
    "frame": ((0.014, 0.015, 0.019), 0.55, 0.5, (0.10, 0.11, 0.13), 0),
    "metal": ((0.06, 0.065, 0.075), 0.30, 0.9, (0.30, 0.32, 0.36), 0),
    "gold": ((0.62, 0.40, 0.12), 0.28, 1.0, (0.95, 0.75, 0.40), 0),
    "glow": ((0.25, 0.80, 1.0), 0.4, 0.0, (0.25, 0.8, 1.0), 18),
    "visor": ((0.30, 0.90, 1.0), 0.15, 0.0, (0.3, 0.9, 1.0), 22),
}
MATS = {}


def make_mat(name, spec):
    base, rough, metal, edge, emis = spec
    m = bpy.data.materials.new("MK9_" + name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emis:
        bsdf.inputs["Base Color"].default_value = (0.01, 0.02, 0.03, 1)
        bsdf.inputs["Emission Color"].default_value = (*base, 1)
        bsdf.inputs["Emission Strength"].default_value = emis * 0.35
        return m
    # Same formula as the UE hero material: AO darkens, edges lift toward the edge tint.
    ca = nt.nodes.new("ShaderNodeVertexColor")
    ca.layer_name = "Col"
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(ca.outputs["Color"], sep.inputs["Color"])
    edge_amt = nt.nodes.new("ShaderNodeMath")
    edge_amt.operation = "SUBTRACT"
    edge_amt.inputs[0].default_value = 1.0
    nt.links.new(sep.outputs["Green"], edge_amt.inputs[1])
    ao = nt.nodes.new("ShaderNodeMapRange")
    ao.inputs["To Min"].default_value = 0.35
    nt.links.new(sep.outputs["Red"], ao.inputs["Value"])
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = (*base, 1)
    mix.inputs["B"].default_value = (*edge, 1)
    nt.links.new(edge_amt.outputs[0], mix.inputs["Factor"])
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    nt.links.new(mix.outputs["Result"], mul.inputs["A"])
    nt.links.new(ao.outputs["Result"], mul.inputs["B"])
    nt.links.new(mul.outputs["Result"], bsdf.inputs["Base Color"])
    return m


for k, v in MAT_SPEC.items():
    MATS[k] = make_mat(k, v)

# ---------------------------------------------------------------- profiles
def rrect(u0, u1, v0, v1, r=(0, 0, 0, 0), seg=1):
    """Rounded/chamfered rectangle, CCW. r = corner radii (ll, lr, ur, ul); seg=1 is a chamfer."""
    corners = [((u0, v0), (1, 1), 180), ((u1, v0), (-1, 1), 270), ((u1, v1), (-1, -1), 0), ((u0, v1), (1, -1), 90)]
    out = []
    for i, ((cu, cv), (du, dv), a0) in enumerate(corners):
        rr = max(0.0, min(r[i], (u1 - u0) * 0.49, (v1 - v0) * 0.49))
        ccu, ccv = cu + du * rr, cv + dv * rr
        for k in range(seg + 1):
            a = rad(a0 + 90.0 * k / seg)
            out.append((ccu + rr * math.cos(a), ccv + rr * math.sin(a)))
    return out


def circle(cu, cv, r, k=24):
    return [(cu + r * math.cos(2 * math.pi * i / k), cv + r * math.sin(2 * math.pi * i / k)) for i in range(k)]


def ring_at(cu, cv, w, d, r, seg=1):
    return rrect(cu - w / 2, cu + w / 2, cv - d / 2, cv + d / 2, r, seg)


def M3(axis, t, p):
    if axis == "Z":
        return Vector((p[0], p[1], t))
    if axis == "Y":
        return Vector((p[0], t, p[1]))
    return Vector((t, p[0], p[1]))  # X: profile (y, z)


# ---------------------------------------------------------------- mesh builders
PARTS = []  # (object, bone)


def bm_loft(sections, axis="Z", caps=True):
    bm = bmesh.new()
    rings = [[bm.verts.new(M3(axis, t, p)) for p in pts] for t, pts in sections]
    n = len(rings[0])
    for r0, r1 in zip(rings, rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((r0[i], r0[j], r1[j], r1[i]))
    if caps:
        bm.faces.new(list(reversed(rings[0])))
        bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_slab(outline, frame, t0, t1, inset=0.0):
    """Outline (u, v) in a plane given by frame=(origin, U, V); thickness from t0 to t1 along U x V.
    The far face is inset (mitred offset) for a tapered edge."""
    o, U, V = frame[0], frame[1], frame[2]
    N = U.cross(V).normalized()

    def off(pts, d):
        if d <= 0:
            return pts
        n = len(pts)
        cx = sum(p[0] for p in pts) / n
        cy = sum(p[1] for p in pts) / n
        out = []
        for i in range(n):
            p = Vector(pts[i])
            a = (p - Vector(pts[i - 1])).normalized()
            b = (Vector(pts[(i + 1) % n]) - p).normalized()
            na = Vector((-a.y, a.x))
            nb = Vector((-b.y, b.x))
            m = (na + nb)
            m = m.normalized() if m.length > 1e-6 else na
            s = d / max(0.3, m.dot(na))
            q = p + m * s
            # keep inward: flip if moved away from centroid
            if (q - Vector((cx, cy))).length > (p - Vector((cx, cy))).length:
                q = p - m * s
            out.append((q.x, q.y))
        return out

    cu = sum(p[0] for p in outline) / len(outline)
    cv = sum(p[1] for p in outline) / len(outline)
    U0, V0 = frame[3], frame[4]
    C = o + U0 * cu + V0 * cv

    def P(uv, t):
        return C + U * (uv[0] - cu) + V * (uv[1] - cv) + N * t

    bm = bmesh.new()
    a = [bm.verts.new(P(p, t0)) for p in outline]
    b = [bm.verts.new(P(p, t1)) for p in off(outline, inset)]
    n = len(a)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new(list(reversed(a)))
    bm.faces.new(b)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def bm_cyl(c, r, h, axis="Z", k=20, r2=None):
    bm = bmesh.new()
    rot = {"Z": Matrix.Identity(4), "X": Matrix.Rotation(rad(90), 4, "Y"), "Y": Matrix.Rotation(rad(90), 4, "X")}[axis]
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=k, radius1=r, radius2=r if r2 is None else r2,
                          depth=h, matrix=Matrix.Translation(c) @ rot)
    return bm


def bm_sphere(c, r, u=20, v=12):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=u, v_segments=v, radius=r, matrix=Matrix.Translation(c))
    return bm


def mirror_bm(bm):
    bmesh.ops.scale(bm, vec=(-1, 1, 1), verts=bm.verts)
    bmesh.ops.reverse_faces(bm, faces=bm.faces)
    return bm


def part(name, bone, mat, bm, bevel=0.008, seg=2, angle=32, cut=None, smooth_angle=34):
    if name in ("Chest", "Belt", "Codpiece", "RearSkirt"):
        mat = "plate"
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    COLL.objects.link(ob)
    ob.data.materials.append(MATS[mat])
    for p in me.polygons:
        p.use_smooth = True
    me.set_sharp_from_angle(angle=rad(smooth_angle))
    if bevel:
        m = ob.modifiers.new("bev", "BEVEL")
        m.width = bevel
        m.segments = seg
        m.limit_method = "ANGLE"
        m.angle_limit = rad(angle)
        m.harden_normals = True
        m.miter_outer = "MITER_ARC"
    if cut:
        m = ob.modifiers.new("cut", "BOOLEAN")
        m.operation = "DIFFERENCE"
        m.solver = "EXACT"
        cc = bpy.data.collections.new(name + "_cut")
        CUT.children.link(cc)
        for i, cbm in enumerate(cut):
            cme = bpy.data.meshes.new(f"{name}_c{i}")
            cbm.to_mesh(cme)
            cbm.free()
            co = bpy.data.objects.new(f"{name}_c{i}", cme)
            cc.objects.link(co)
            co.hide_render = True
        m.operand_type = "COLLECTION"
        m.collection = cc
    w = ob.modifiers.new("wn", "WEIGHTED_NORMAL")
    w.keep_sharp = True
    w.mode = "FACE_AREA_WITH_ANGLE"
    PARTS.append((ob, bone))
    return ob


def sides(fn):
    """Build a part for each side: fn(s, tag, bone_suffix) with s=+1 for _r (+X)."""
    for s, tag in ((1, "r"), (-1, "l")):
        fn(s, tag.upper(), tag)


def groove_box(c, size):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(c) @ Matrix.Diagonal((*size, 1)))
    return bm


def groove_rot(c, size, rx=0, ry=0, rz=0):
    bm = bmesh.new()
    R = (Matrix.Rotation(rad(rz), 4, "Z") @ Matrix.Rotation(rad(ry), 4, "Y") @ Matrix.Rotation(rad(rx), 4, "X"))
    bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(c) @ R @ Matrix.Diagonal((*size, 1)))
    return bm


def F(origin, yaw=0, pitch=0, roll=0, plane="XZ"):
    """Frame for bm_slab. plane XZ: outline (x, z), thickness along -Y (front) by default.
    plane YZ: outline (y, z), thickness along +X. plane XY: outline (x, y), thickness +Z."""
    R = (Matrix.Rotation(rad(yaw), 3, "Z") @ Matrix.Rotation(rad(pitch), 3, "X") @ Matrix.Rotation(rad(roll), 3, "Y"))
    if plane == "XZ":
        U, V = Vector((1, 0, 0)), Vector((0, 0, 1))  # N = U x V = (0,-1,0): toward the front
    elif plane == "YZ":
        U, V = Vector((0, 1, 0)), Vector((0, 0, 1))  # N = +X
    else:
        U, V = Vector((1, 0, 0)), Vector((0, 1, 0))  # N = +Z
    o = Vector(origin)
    return (o, R @ U, R @ V, U, V)


def mx(pts):
    return [(-u, v) for (u, v) in pts][::-1]


# ================================================================ the hero
def build():
    # ------------------------------------------------ head (pivot 0,-0.01,1.982)
    # Kestrel. The smoked face tapers to a single projecting chin below a swept cowl.
    def carapace(name, mat, rows):
        part(name, "head", mat, bm_loft([(z,ring_at(0,y,w,d,(w*.28,)*4,3))
                                         for z,y,w,d in rows]), bevel=.003)
    carapace("Mask","frame",[(1.97,-.097,.036,.074),(2.04,-.037,.191,.224),
                              (2.128,-.007,.243,.29),(2.18,.026,.216,.187)])
    carapace("Crown","armor",[(2.124,.009,.257,.31),(2.166,.013,.261,.334),
                              (2.214,.039,.206,.264),(2.242,.062,.109,.161)])
    for sign in (-1,1):
        def blade(name,mat,x,outline,width=.018):
            bm=bm_slab(outline,F((x,0,0),plane="YZ"),0,width,.002)
            part(name,"head",mat,mirror_bm(bm) if sign<0 else bm,bevel=.002)
        blade("Ear","plate",.092,[(-.03,2.09),(.118,2.113),(.305,2.30),(.096,2.208)],.033)
        blade("EarEdge","armor",.111,[(.01,2.16),(.126,2.161),(.305,2.30),(.075,2.209)])
        blade("Mandible","armor",.088,[(-.129,2.002),(.112,2.083),(.155,2.164),(.013,2.125)],.037)
        blade("Chevron","signal",.125,[(-.072,2.041),(.044,2.08),(.061,2.097),(-.047,2.064)],.004)
        for x,r,mat in [(.098,.043,"metal"),(.111,.028,"gold"),(.12,.021,"frame")]:
            part("Coupler","head",mat,bm_cyl(Vector((sign*x,.055,2.056)),r,.015,"X"),bevel=.002)
        # Each half of the lens sweeps back around the mask.
        for name,mat,y,outline in [
            ("Socket","plate",-.139,[(0,2.056),(.114,2.099),(.119,2.143),(0,2.115)]),
            ("Optic","visor",-.15,[(0,2.081),(.07,2.091),(.115,2.12),(.05,2.103),(0,2.091)]),
            ("Brow","armor",-.151,[(0,2.11),(.117,2.143),(.112,2.172),(.018,2.176),(0,2.156)])]:
            bm=bm_slab(outline,F((0,y,0),yaw=28),0,.015,.001)
            part(name,"head",mat,mirror_bm(bm) if sign<0 else bm,bevel=.001)
    part("Neck", "head", "metal", bm_cyl(Vector((0, 0.0, 1.985)), 0.05, 0.08), bevel=0.004,
         cut=[groove_box((0, 0, z), (0.2, 0.2, 0.006)) for z in (1.97, 1.99)])

    # ------------------------------------------------ torso (pivot 0,0,1.362)
    part("WaistCore", "torso", "frame", bm_cyl(Vector((0, 0.02, 1.43)), 0.10, 0.16), bevel=0.004)
    for i, (z, w, d) in enumerate(((1.385, 0.24, 0.19), (1.425, 0.255, 0.20), (1.465, 0.27, 0.21))):
        part(f"WaistRing{i}", "torso", "metal", bm_loft([(z - 0.014, ring_at(0, 0.01, w, d, (0.05,) * 4)),
                                                         (z + 0.014, ring_at(0, 0.01, w + 0.01, d + 0.01, (0.05,) * 4))]),
             bevel=0.005)
    chest = [
        (1.470, ring_at(0, 0.02, 0.32, 0.24, (0.06, 0.06, 0.06, 0.06))),
        (1.560, ring_at(0, 0.0, 0.46, 0.31, (0.10, 0.10, 0.08, 0.08))),
        (1.690, ring_at(0, -0.022, 0.57, 0.37, (0.12, 0.12, 0.09, 0.09))),
        (1.820, ring_at(0, -0.015, 0.55, 0.36, (0.12, 0.12, 0.09, 0.09))),
        (1.890, ring_at(0, 0.0, 0.42, 0.30, (0.10, 0.10, 0.08, 0.08))),
        (1.930, ring_at(0, 0.01, 0.28, 0.22, (0.07, 0.07, 0.06, 0.06))),
    ]
    part("Chest", "torso", "armor", bm_loft(chest), bevel=0.012, seg=3,
         cut=[groove_box((0, -0.22, 1.53), (0.006, 0.06, 0.12)),
              groove_rot((0.16, -0.2, 1.60), (0.006, 0.08, 0.2), ry=-55),
              groove_rot((-0.16, -0.2, 1.60), (0.006, 0.08, 0.2), ry=55),
              groove_box((0, 0, 1.84), (0.7, 0.5, 0.006))])

    def pec(s, T, b):
        o = [(0.06, 1.70), (0.19, 1.725), (0.225, 1.80), (0.19, 1.85), (0.07, 1.84), (0.05, 1.77)]
        bm = bm_slab(o, F((0, -0.19, 0), pitch=-10), 0, 0.022, 0.008)
        if s < 0:
            mirror_bm(bm)
        part(f"Pec{T}", "torso", "plate", bm, bevel=0.006)
        vent = [(0.245, 1.58), (0.285, 1.58), (0.285, 1.70), (0.245, 1.70)]
        bm = bm_slab([(v, z) for v, z in [(-0.12, 1.57), (0.06, 1.57), (0.06, 1.70), (-0.10, 1.70)]],
                     F((0.255 if s > 0 else -0.275, 0, 0), plane="YZ"), 0, 0.02, 0.004)
        part(f"ChestVent{T}", "torso", "frame", bm, bevel=0.003,
             cut=[groove_box((s * 0.28, y, 1.635), (0.03, 0.008, 0.10)) for y in (-0.08, -0.05, -0.02, 0.01, 0.04)])
    sides(pec)
    part("CoreRing", "torso", "gold", bm_cyl(Vector((0, -0.215, 1.625)), 0.068, 0.04, axis="Y", k=6), bevel=0.006, angle=40)
    part("CoreHousing", "torso", "frame", bm_cyl(Vector((0, -0.228, 1.625)), 0.055, 0.03, axis="Y", k=6), bevel=0.003, angle=40)
    part("Core", "torso", "glow", bm_cyl(Vector((0, -0.240, 1.625)), 0.042, 0.012, axis="Y", k=6), bevel=0)
    part("Collar", "torso", "gold", bm_loft([(1.905, ring_at(0, 0.01, 0.24, 0.2, (0.06,) * 4)),
                                             (1.935, ring_at(0, 0.01, 0.20, 0.17, (0.05,) * 4))]), bevel=0.004)
    part("Abs", "torso", "armor", bm_slab([(-0.085, 1.40), (0.085, 1.40), (0.10, 1.47), (-0.10, 1.47)],
                                          F((0, -0.10, 0), pitch=-6), 0, 0.03, 0.008), bevel=0.004,
         cut=[groove_box((0, -0.14, 1.435), (0.3, 0.06, 0.006))])

    # ------------------------------------------------ pelvis (bone body)
    part("Pelvis", "body", "frame", bm_loft([(1.19, ring_at(0, 0.01, 0.24, 0.18, (0.05,) * 4)),
                                             (1.34, ring_at(0, 0.01, 0.30, 0.22, (0.06,) * 4))]), bevel=0.006)
    part("Belt", "body", "armor", bm_loft([(1.295, ring_at(0, 0.0, 0.34, 0.26, (0.07, 0.07, 0.06, 0.06))),
                                           (1.365, ring_at(0, 0.0, 0.33, 0.25, (0.07, 0.07, 0.06, 0.06)))]), bevel=0.008)
    part("BeltGlow", "body", "glow", bm_slab([(-0.05, 1.322), (0.05, 1.322), (0.05, 1.336), (-0.05, 1.336)],
                                             F((0, -0.128, 0)), 0, 0.008, 0), bevel=0)
    part("Codpiece", "body", "armor", bm_slab([(-0.085, 1.30), (0.085, 1.30), (0.065, 1.20), (0.0, 1.15), (-0.065, 1.20)],
                                              F((0, -0.12, 0), pitch=-10), 0, 0.035, 0.01), bevel=0.006)
    part("CodGold", "body", "gold", bm_slab([(-0.02, 1.26), (0.02, 1.26), (0.0, 1.20)],
                                            F((0, -0.158, 0), pitch=-10), 0, 0.006, 0.0), bevel=0.002)

    def tasset(s, T, b):
        o = [(-0.11, 1.36), (0.08, 1.36), (0.075, 1.18), (0.02, 1.12), (-0.07, 1.13)]
        bm = bm_slab(o, F((0.175, 0, 0), roll=-12, plane="YZ"), 0, 0.026, 0.008)
        if s < 0:
            mirror_bm(bm)
        part(f"Tasset{T}", "body", "armor", bm, bevel=0.006,
             cut=[groove_box((s * 0.21, -0.02, 1.25), (0.1, 0.25, 0.006))])
        o2 = [(-0.09, 1.34), (0.04, 1.34), (0.035, 1.27), (-0.08, 1.27)]
        bm = bm_slab(o2, F((0.203, 0, 0), roll=-12, plane="YZ"), 0, 0.008, 0.003)
        if s < 0:
            mirror_bm(bm)
        part(f"TassetPlate{T}", "body", "plate", bm, bevel=0.002)
    sides(tasset)
    part("RearSkirt", "body", "armor", bm_slab([(-0.12, 1.34), (0.12, 1.34), (0.09, 1.19), (-0.09, 1.19)],
                                               F((0, 0.12, 0), pitch=12), 0, -0.03, 0), bevel=0.006)

    # ------------------------------------------------ arms
    def arm(s, T, b):
        sh, el, fi = f"shoulder_{b}", f"elbow_{b}", f"fist_{b}"
        X = lambda x: s * x

        def side_bm(bm):
            return mirror_bm(bm) if s < 0 else bm
        part(f"ShoulderBall{T}", sh, "metal", bm_sphere(Vector((X(0.31), 0, 1.81)), 0.072), bevel=0)
        # Pauldron shell: lofted outward along X with a raked, rounded profile (u = y, v = z).
        secs = [
            (0.255, rrect(-0.13, 0.13, 1.76, 1.94, (0.03, 0.03, 0.06, 0.07))),
            (0.36, rrect(-0.16, 0.155, 1.72, 1.985, (0.05, 0.05, 0.10, 0.11))),
            (0.46, rrect(-0.15, 0.14, 1.73, 1.975, (0.06, 0.05, 0.10, 0.11))),
            (0.505, rrect(-0.10, 0.10, 1.77, 1.935, (0.04, 0.04, 0.06, 0.06))),
        ]
        bm = bm_loft(secs, axis="X")
        part(f"Pauldron{T}", sh, "armor", side_bm(bm), bevel=0.01, seg=3,
             cut=[groove_box((X(0.40), 0, 1.985), (0.006, 0.4, 0.05)), groove_box((X(0.40), -0.17, 1.80), (0.3, 0.05, 0.006))])
        plate = [(-0.11, 1.76), (0.09, 1.76), (0.10, 1.90), (0.04, 1.94), (-0.09, 1.92)]
        part(f"PauldronPlate{T}", sh, "plate", side_bm(bm_slab(plate, F((0.498, 0, 0), plane="YZ"), 0, 0.02, 0.008)), bevel=0.004)
        part(f"PauldronGlow{T}", sh, "glow", side_bm(bm_slab([(-0.08, 1.845), (0.07, 1.845), (0.07, 1.857), (-0.08, 1.857)],
                                                              F((0.512, 0, 0), plane="YZ"), 0, 0.008, 0)), bevel=0)
        fin = [(-0.06, 1.97), (0.10, 1.96), (0.20, 2.06), (0.16, 2.065), (0.02, 2.0)]
        part(f"PauldronFin{T}", sh, "armor", side_bm(bm_slab(fin, F((0.39, 0, 0), plane="YZ"), 0, 0.02, 0.005)), bevel=0.004)
        part(f"PauldronFinGold{T}", sh, "gold", side_bm(bm_slab([(0.10, 1.985), (0.17, 2.045), (0.16, 2.05), (0.09, 1.99)],
                                                                 F((0.387, 0, 0), plane="YZ"), 0, 0.026, 0)), bevel=0)
        # Upper arm.
        part(f"UpperArm{T}", sh, "frame", bm_cyl(Vector((X(0.315), -0.005, 1.62)), 0.052, 0.28), bevel=0.004,
             cut=[groove_box((X(0.315), 0, z), (0.2, 0.2, 0.006)) for z in (1.56, 1.60, 1.64)])
        ua = [(1.53, ring_at(X(0.33), -0.005, 0.12, 0.13, (0.03,) * 4)), (1.70, ring_at(X(0.335), -0.005, 0.135, 0.14, (0.035,) * 4))]
        part(f"UpperArmGuard{T}", sh, "armor", bm_loft(ua), bevel=0.006)
        part(f"Elbow{T}", el, "metal", bm_cyl(Vector((X(0.32), -0.01, 1.442)), 0.058, 0.13, axis="X"), bevel=0.005)
        part(f"ElbowCap{T}", el, "plate", bm_loft([(1.40, ring_at(X(0.32), 0.05, 0.11, 0.06, (0.02, 0.02, 0.03, 0.03))),
                                                   (1.50, ring_at(X(0.32), 0.055, 0.09, 0.05, (0.02, 0.02, 0.025, 0.025)))]), bevel=0.004)
        # Gauntlet: flared forearm armour.
        g = [
            (1.42, ring_at(X(0.325), -0.012, 0.13, 0.15, (0.03, 0.03, 0.04, 0.04))),
            (1.35, ring_at(X(0.333), -0.016, 0.175, 0.19, (0.04, 0.04, 0.05, 0.05))),
            (1.21, ring_at(X(0.33), -0.02, 0.16, 0.175, (0.04, 0.04, 0.05, 0.05))),
            (1.11, ring_at(X(0.325), -0.025, 0.125, 0.135, (0.03, 0.03, 0.035, 0.035))),
        ]
        part(f"Gauntlet{T}", el, "armor", bm_loft(g), bevel=0.008, seg=3,
             cut=[groove_box((X(0.33), -0.02, 1.25), (0.3, 0.3, 0.006)), groove_box((X(0.42), -0.02, 1.30), (0.03, 0.3, 0.006))])
        gp = [(-0.07, 1.14), (0.04, 1.14), (0.06, 1.33), (0.0, 1.37), (-0.08, 1.33)]
        part(f"GauntletPlate{T}", el, "plate", side_bm(bm_slab(gp, F((0.405, 0, 0), plane="YZ"), 0, 0.018, 0.006)), bevel=0.003)
        part(f"GauntletGlow{T}", el, "glow", side_bm(bm_slab([(-0.105, 1.16), (-0.095, 1.16), (-0.095, 1.31), (-0.105, 1.31)],
                                                              F((X(0.0), 0, 0), plane="YZ"), 0.39, 0.41, 0)) if False else
             bm_slab([(-0.006, 1.16), (0.006, 1.16), (0.006, 1.31), (-0.006, 1.31)], F((X(0.33), -0.103, 0)), 0, 0.008, 0), bevel=0)
        part(f"Wrist{T}", fi, "frame", bm_cyl(Vector((X(0.32), -0.03, 1.08)), 0.042, 0.06), bevel=0.003)
        fist = [(1.075, ring_at(X(0.32), -0.03, 0.085, 0.10, (0.02,) * 4)), (1.00, ring_at(X(0.32), -0.035, 0.095, 0.115, (0.025,) * 4)),
                (0.955, ring_at(X(0.32), -0.035, 0.08, 0.10, (0.025,) * 4))]
        part(f"Fist{T}", fi, "frame", bm_loft(fist), bevel=0.005,
             cut=[groove_box((X(0.32), -0.09, z), (0.12, 0.03, 0.005)) for z in (0.985, 1.01)])
        part(f"Knuckle{T}", fi, "armor", bm_loft([(1.06, ring_at(X(0.33), -0.03, 0.05, 0.11, (0.015,) * 4)),
                                                  (0.98, ring_at(X(0.345), -0.035, 0.05, 0.12, (0.02,) * 4))]), bevel=0.004)
    sides(arm)
    # ------------------------------------------------ legs
    def leg(s, T, b):
        hp, kn, an = f"hip_{b}", f"knee_{b}", f"ankle_{b}"
        X = lambda x: s * x

        def side_bm(bm):
            return mirror_bm(bm) if s < 0 else bm
        part(f"HipBall{T}", hp, "metal", bm_sphere(Vector((X(0.125), 0, 1.255)), 0.072), bevel=0)
        part(f"ThighFrame{T}", hp, "frame", bm_cyl(Vector((X(0.125), 0.0, 1.0)), 0.06, 0.42), bevel=0.004)
        th = [
            (1.215, ring_at(X(0.13), 0.0, 0.16, 0.19, (0.05, 0.05, 0.05, 0.05))),
            (1.12, ring_at(X(0.135), -0.008, 0.19, 0.225, (0.06, 0.06, 0.07, 0.07))),
            (0.93, ring_at(X(0.132), -0.01, 0.175, 0.205, (0.055, 0.055, 0.06, 0.06))),
            (0.815, ring_at(X(0.128), -0.012, 0.14, 0.165, (0.04, 0.04, 0.045, 0.045))),
        ]
        part(f"Thigh{T}", hp, "armor", bm_loft(th), bevel=0.01, seg=3,
             cut=[groove_box((X(0.13), -0.1, 1.02), (0.3, 0.06, 0.006)), groove_box((X(0.23), 0, 1.06), (0.04, 0.3, 0.006))])
        tp = [(-0.06, 0.88), (0.06, 0.88), (0.07, 1.10), (0.0, 1.14), (-0.07, 1.10)]
        tp = [(u * 0.75, 0.88 + (v - 0.88) * 0.85) for (u, v) in tp]
        part(f"ThighPlate{T}", hp, "plate", bm_slab([(u + X(0.132), v) for (u, v) in tp], F((0, -0.108, 0), pitch=-3), 0, 0.012, 0.004),
             bevel=0.003)
        part(f"Knee{T}", kn, "metal", bm_cyl(Vector((X(0.125), -0.015, 0.722)), 0.062, 0.15, axis="X"), bevel=0.005)
        kc = [(-0.07, 0.655), (0.07, 0.655), (0.085, 0.755), (0.0, 0.83), (-0.085, 0.755)]
        part(f"KneeCap{T}", kn, "plate", bm_slab([(u + X(0.125), v) for (u, v) in kc], F((0, -0.085, 0), pitch=6), 0, 0.05, 0.016),
             bevel=0.008, seg=3)
        part(f"KneeGold{T}", kn, "gold", bm_slab([(u + X(0.125), v) for (u, v) in [(-0.03, 0.80), (0.03, 0.80), (0.0, 0.825)]],
                                                 F((0, -0.137, 0), pitch=6), 0, 0.006, 0), bevel=0.001)
        sh = [
            (0.690, ring_at(X(0.125), -0.01, 0.16, 0.19, (0.05, 0.05, 0.05, 0.05))),
            (0.580, ring_at(X(0.127), 0.02, 0.20, 0.27, (0.06, 0.06, 0.09, 0.09))),
            (0.400, ring_at(X(0.128), 0.04, 0.215, 0.29, (0.065, 0.065, 0.10, 0.10))),
            (0.250, ring_at(X(0.126), 0.05, 0.18, 0.23, (0.05, 0.05, 0.07, 0.07))),
            (0.175, ring_at(X(0.125), 0.06, 0.145, 0.18, (0.04, 0.04, 0.05, 0.05))),
        ]
        part(f"Shin{T}", kn, "plate", bm_loft(sh), bevel=0.01, seg=3,
             cut=[groove_box((X(0.125), 0.0, 0.47), (0.3, 0.4, 0.006)), groove_box((X(0.125), -0.12, 0.33), (0.3, 0.05, 0.006))])
        sp = [(-0.065, 0.36), (0.065, 0.36), (0.075, 0.58), (0.0, 0.64), (-0.075, 0.58)]
        part(f"ShinPlate{T}", kn, "plate", bm_slab([(u + X(0.127), v) for (u, v) in sp], F((0, -0.12, 0), pitch=-9), 0, 0.022, 0.008),
             bevel=0.004)
        for k, xo in enumerate((-0.085, 0.085)):
            part(f"ShinGlow{T}{k}", kn, "glow", bm_slab([(xo - 0.005, 0.27), (xo + 0.005, 0.27), (xo + 0.005, 0.50), (xo - 0.005, 0.50)],
                                                       F((X(0.127), -0.112, 0), pitch=-9), 0, 0.012, 0), bevel=0)
        # Calf thruster housing on the back.
        part(f"Calf{T}", kn, "frame", bm_loft([(0.56, ring_at(X(0.125), 0.17, 0.12, 0.06, (0.02,) * 4)),
                                               (0.32, ring_at(X(0.125), 0.20, 0.14, 0.07, (0.025,) * 4))]), bevel=0.005,
             cut=[groove_box((X(0.125), 0.24, z), (0.1, 0.04, 0.008)) for z in (0.37, 0.40, 0.43, 0.46, 0.49)])
        part(f"CalfGlow{T}", kn, "glow", bm_slab([(-0.03, 0.34), (0.03, 0.34), (0.03, 0.36), (-0.03, 0.36)],
                                                 F((X(0.125), 0.236, 0)), 0, -0.006, 0), bevel=0)
        part(f"Piston{T}", kn, "gold", bm_cyl(Vector((X(0.125 + 0.105), 0.03, 0.56)), 0.014, 0.22), bevel=0.002)
        part(f"PistonSleeve{T}", kn, "metal", bm_cyl(Vector((X(0.125 + 0.105), 0.03, 0.47)), 0.022, 0.10), bevel=0.003)
        part(f"AnkleBall{T}", an, "metal", bm_sphere(Vector((X(0.125), 0.075, 0.142)), 0.05), bevel=0)
        ft = [
            (0.19, rrect(X(0.125) - 0.06, X(0.125) + 0.06, 0.0, 0.09, (0.01, 0.01, 0.03, 0.03))),
            (0.06, rrect(X(0.125) - 0.078, X(0.125) + 0.078, 0.0, 0.17, (0.012, 0.012, 0.05, 0.05))),
            (-0.08, rrect(X(0.125) - 0.082, X(0.125) + 0.082, 0.0, 0.105, (0.012, 0.012, 0.04, 0.04))),
            (-0.20, rrect(X(0.125) - 0.078, X(0.125) + 0.078, 0.0, 0.07, (0.012, 0.012, 0.03, 0.03))),
            (-0.265, rrect(X(0.125) - 0.055, X(0.125) + 0.055, 0.0, 0.035, (0.01, 0.01, 0.015, 0.015))),
        ]
        part(f"Foot{T}", an, "armor", bm_loft(ft, axis="Y"), bevel=0.008, seg=3,
             cut=[groove_box((X(0.125), -0.13, 0.1), (0.3, 0.006, 0.2))])
        part(f"Toe{T}", an, "plate", bm_loft([(-0.14, rrect(X(0.125) - 0.07, X(0.125) + 0.07, 0.035, 0.105, (0.01, 0.01, 0.03, 0.03))),
                                              (-0.255, rrect(X(0.125) - 0.05, X(0.125) + 0.05, 0.03, 0.06, (0.01, 0.01, 0.015, 0.015)))],
                                             axis="Y"), bevel=0.005)
        part(f"Sole{T}", an, "frame", bm_loft([(0.20, rrect(X(0.125) - 0.065, X(0.125) + 0.065, -0.003, 0.022, (0.005,) * 4)),
                                               (-0.27, rrect(X(0.125) - 0.06, X(0.125) + 0.06, -0.003, 0.022, (0.005,) * 4))],
                                              axis="Y"), bevel=0.004)
    sides(leg)

    # ------------------------------------------------ back: reactor, binders, thrusters
    pk = [
        (1.46, ring_at(0, 0.235, 0.30, 0.16, (0.04, 0.04, 0.05, 0.05))),
        (1.60, ring_at(0, 0.25, 0.40, 0.20, (0.05, 0.05, 0.07, 0.07))),
        (1.80, ring_at(0, 0.245, 0.38, 0.19, (0.05, 0.05, 0.07, 0.07))),
        (1.87, ring_at(0, 0.235, 0.26, 0.15, (0.04, 0.04, 0.05, 0.05))),
    ]
    part("Pack", "reactor", "armor", bm_loft(pk), bevel=0.01, seg=3,
         cut=[groove_box((0, 0.35, 1.70), (0.5, 0.1, 0.006)), groove_box((0, 0.35, 1.54), (0.5, 0.1, 0.006))])
    part("PackFrame", "reactor", "frame", bm_loft([(1.50, ring_at(0, 0.335, 0.20, 0.06, (0.02,) * 4)),
                                                   (1.82, ring_at(0, 0.335, 0.22, 0.06, (0.02,) * 4))]), bevel=0.004,
         cut=[groove_box((0, 0.37, z), (0.16, 0.03, 0.01)) for z in (1.58, 1.61, 1.64, 1.67)])
    for z in (1.58, 1.61, 1.64, 1.67):
        part(f"PackGlow{int(z * 100)}", "reactor", "glow", bm_slab([(-0.075, z - 0.004), (0.075, z - 0.004), (0.075, z + 0.004), (-0.075, z + 0.004)],
                                                                    F((0, 0.355, 0)), 0, -0.004, 0), bevel=0)
    def back(s, T, b):
        X = lambda x: s * x

        def side_bm(bm):
            return mirror_bm(bm) if s < 0 else bm
        wb, th = f"wing_{b}", f"thruster_{b}"
        part(f"WingHinge{T}", wb, "metal", bm_cyl(Vector((X(0.26), 0.36, 1.762)), 0.045, 0.07, axis="Y"), bevel=0.004)
        wsec = [
            (1.70, ring_at(X(0.255), 0.37, 0.07, 0.05, (0.02,) * 4)),
            (1.86, ring_at(X(0.31), 0.39, 0.13, 0.055, (0.025,) * 4)),
            (2.12, ring_at(X(0.385), 0.42, 0.115, 0.045, (0.02,) * 4)),
            (2.38, ring_at(X(0.43), 0.45, 0.06, 0.03, (0.012,) * 4)),
            (2.45, ring_at(X(0.44), 0.455, 0.02, 0.016, (0.006,) * 4)),
        ]
        part(f"Wing{T}", wb, "armor", bm_loft(wsec), bevel=0.006,
             cut=[groove_rot((X(0.36), 0.40, z), (0.2, 0.2, 0.006), ry=s * -15) for z in (1.95, 2.20)])
        part(f"WingPlate{T}", wb, "plate", bm_loft([
            (1.90, ring_at(X(0.32), 0.392, 0.10, 0.065, (0.02,) * 4)),
            (2.08, ring_at(X(0.375), 0.414, 0.095, 0.055, (0.02,) * 4))]), bevel=0.004)
        part(f"WingGlow{T}", wb, "glow", bm_loft([
            (1.80, ring_at(X(0.33), 0.385, 0.012, 0.065, (0.003,) * 4)),
            (2.36, ring_at(X(0.455), 0.445, 0.012, 0.04, (0.003,) * 4))]), bevel=0)
        bell = [(1.47, circle(X(0.19), 0.32, 0.055, 20)), (1.40, circle(X(0.19), 0.32, 0.07, 20)),
                (1.33, circle(X(0.19), 0.32, 0.09, 20)), (1.31, circle(X(0.19), 0.32, 0.088, 20))]
        part(f"Thruster{T}", th, "metal", bm_loft(bell), bevel=0.004,
             cut=[groove_box((X(0.19), 0.32, z), (0.3, 0.3, 0.006)) for z in (1.42, 1.38)])
        part(f"ThrusterInner{T}", th, "frame", bm_cyl(Vector((X(0.19), 0.32, 1.32)), 0.078, 0.02), bevel=0)
        part(f"ThrusterGlow{T}", th, "glow", bm_cyl(Vector((X(0.19), 0.32, 1.307)), 0.06, 0.006), bevel=0)
    sides(back)


# ================================================================ helpers
def apply_all():
    dg = bpy.context.evaluated_depsgraph_get()
    for ob, _ in PARTS:
        ev = ob.evaluated_get(dg)
        me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
        old = ob.data
        ob.modifiers.clear()
        ob.data = me
        bpy.data.meshes.remove(old)
    for c in list(CUT.children):
        for o in list(c.objects):
            bpy.data.objects.remove(o, do_unlink=True)


def parent_to_bones():
    for ob, bone in PARTS:
        b = RIG.data.bones[bone]
        ob.parent = RIG
        ob.parent_type = "BONE"
        ob.parent_bone = bone
        ob.matrix_parent_inverse = (RIG.matrix_world @ b.matrix_local @ Matrix.Translation((0, b.length, 0))).inverted()


def bake_vertex_colors():
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 48
    sc.cycles.device = "CPU"
    if sc.world is None:
        sc.world = bpy.data.worlds.new("W")
    sc.world.light_settings.distance = 0.09
    for ob, _ in PARTS:
        me = ob.data
        for a in list(me.color_attributes):
            me.color_attributes.remove(a)
        a = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
        me.color_attributes.active_color = a
        me.attributes.active_color = a
    bpy.ops.object.select_all(action="DESELECT")
    for ob, _ in PARTS:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0][0]
    try:
        bpy.ops.object.bake(type="AO", target="VERTEX_COLORS")
        print("MK9 AO baked")
    except Exception as e:
        print("MK9 AO bake failed:", e)
        for ob, _ in PARTS:
            for d in ob.data.color_attributes["Col"].data:
                d.color = (1, 1, 1, 1)
    # Edge mask (G = 1 - convex edge), so a mesh without colours stays neutral (white).
    for ob, _ in PARTS:
        me = ob.data
        bm = bmesh.new()
        bm.from_mesh(me)
        edge = [0.0] * len(bm.verts)
        for e in bm.edges:
            if len(e.link_faces) == 2:
                a = e.calc_face_angle_signed(0.0)
                if a > 0:
                    v = min(1.0, max(0.0, (a - 0.28) / 0.35))
                    for vv in e.verts:
                        edge[vv.index] = max(edge[vv.index], v)
        bm.free()
        col = me.color_attributes["Col"].data
        for i, d in enumerate(col):
            ao = d.color[0]
            ao = min(1.0, ao * 1.15)
            d.color = (ao, 1.0 - edge[i], 1.0, 1.0)


# ---------------------------------------------------------------- posing (preview only)
def rot_bone(name, axis, deg):
    """Rotate a pose bone about a world axis through its head."""
    pb = RIG.pose.bones[name]
    bpy.context.view_layer.update()
    M = pb.matrix.copy()
    h = M.translation.copy()
    R = Matrix.Rotation(rad(deg), 4, Vector(axis))
    pb.matrix = Matrix.Translation(h) @ R @ Matrix.Translation(-h) @ M
    bpy.context.view_layer.update()


def pose(kind):
    RIG.data.pose_position = "POSE"
    for pb in RIG.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    side = (1, 0, 0)
    if kind == "stance":
        rot_bone("shoulder_r", (0, 1, 0), -10)
        rot_bone("shoulder_l", (0, 1, 0), 10)
        rot_bone("elbow_r", (1, 0, 0), 25)
        rot_bone("elbow_l", (1, 0, 0), 25)
        rot_bone("wing_r", (0, 1, 0), -8)
        rot_bone("wing_l", (0, 1, 0), 8)
    elif kind == "run":
        rot_bone("body", side, 0)
        rot_bone("torso", side, 14)
        rot_bone("hip_r", side, -40)
        rot_bone("knee_r", side, 30)
        rot_bone("ankle_r", side, 10)
        rot_bone("hip_l", side, 30)
        rot_bone("knee_l", side, 60)
        rot_bone("ankle_l", side, -15)
        rot_bone("shoulder_r", side, 35)
        rot_bone("elbow_r", side, -50)
        rot_bone("shoulder_l", side, -35)
        rot_bone("elbow_l", side, -60)
        rot_bone("wing_r", (0, 1, 0), 18)
        rot_bone("wing_l", (0, 1, 0), -18)
        rot_bone("wing_r", side, 20)
        rot_bone("wing_l", side, 20)
        rot_bone("head", side, -10)


# ---------------------------------------------------------------- render
def setup_render():
    sc = bpy.context.scene
    for eng in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT"):
        try:
            sc.render.engine = eng
            break
        except Exception:
            pass
    sc.render.resolution_x = 760
    sc.render.resolution_y = 1000
    sc.render.film_transparent = False
    try:
        sc.view_settings.view_transform = "AgX"
        sc.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        pass
    w = sc.world
    w.use_nodes = True
    bg = w.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (0.045, 0.055, 0.075, 1)
    bg.inputs["Strength"].default_value = 0.35

    def light(name, kind, loc, energy, color, size=1.0, target=(0, 0, 1.2)):
        ld = bpy.data.lights.new(name, kind)
        ld.energy = energy
        ld.color = color
        if kind == "AREA":
            ld.size = size
        lo = bpy.data.objects.new(name, ld)
        COLL.objects.link(lo)
        lo.location = loc
        d = Vector(target) - Vector(loc)
        lo.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        return lo
    light("Key", "AREA", (-2.2, -2.6, 3.2), 450, (1.0, 0.95, 0.9), 2.5)
    light("RimCyan", "AREA", (2.4, 2.2, 2.4), 700, (0.35, 0.75, 1.0), 1.5)
    light("RimAmber", "AREA", (-2.6, 2.0, 1.6), 500, (1.0, 0.55, 0.2), 1.5)
    light("Fill", "AREA", (2.6, -2.4, 0.8), 160, (0.6, 0.7, 1.0), 3.0)
    # Ground disc.
    bpy.ops.mesh.primitive_circle_add(vertices=64, radius=3.0, fill_type="NGON", location=(0, 0, -0.002))
    g = bpy.context.active_object
    gm = bpy.data.materials.new("Ground")
    gm.use_nodes = True
    gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.02, 0.022, 0.026, 1)
    gm.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.35
    g.data.materials.append(gm)


def shoot(name, loc, target=(0, 0, 1.15), lens=50):
    sc = bpy.context.scene
    cd = bpy.data.cameras.new(name)
    cd.lens = lens
    co = bpy.data.objects.new(name, cd)
    COLL.objects.link(co)
    co.location = loc
    co.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    sc.camera = co
    path = f"{OUT}/render_{name}.png"
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    return path


def sheet(paths, out):
    import numpy as np
    imgs = []
    for p in paths:
        im = bpy.data.images.load(p)
        a = np.array(im.pixels[:], dtype=np.float32).reshape(im.size[1], im.size[0], 4)
        imgs.append(a)
    h = max(a.shape[0] for a in imgs)
    row = np.concatenate([np.pad(a, ((0, h - a.shape[0]), (0, 0), (0, 0))) for a in imgs], axis=1)
    out_im = bpy.data.images.new("sheet", row.shape[1], row.shape[0], alpha=True)
    out_im.pixels[:] = row.ravel()
    out_im.filepath_raw = out
    out_im.file_format = "PNG"
    out_im.save()


# ---------------------------------------------------------------- export
def export():
    RIG.data.pose_position = "REST"
    bpy.context.view_layer.update()
    by_bone = {}
    for ob, bone in PARTS:
        by_bone.setdefault(bone, []).append(ob)
    index = []
    tris_total = 0
    for bone, obs in by_bone.items():
        h = RIG.data.bones[bone].head_local
        mats = []
        chunks = {}
        for ob in obs:
            me = ob.data
            me.calc_loop_triangles()
            normals = me.corner_normals
            col = me.color_attributes.get("Col")
            mname = ob.material_slots[0].material.name[4:]
            if mname not in mats:
                mats.append(mname)
            mid = mats.index(mname)
            ch = chunks.setdefault(mid, {"v": [], "n": [], "c": [], "uv": [], "t": [], "map": {}})
            seen_faces = set()
            for lt in me.loop_triangles:
                idx = []
                for li in lt.loops:
                    vi = me.loops[li].vertex_index
                    n = normals[li].vector
                    key = (ob.name, vi, round(n.x, 3), round(n.y, 3), round(n.z, 3))
                    k = ch["map"].get(key)
                    if k is None:
                        p = me.vertices[vi].co
                        k = len(ch["v"]) // 3
                        ch["map"][key] = k
                        ue = ((p.x - h.x) * 100, -(p.y - h.y) * 100, (p.z - h.z) * 100)
                        ch["v"] += [round(c, 3) for c in ue]
                        ch["n"] += [round(n.x, 4), round(-n.y, 4), round(n.z, 4)]
                        c = col.data[vi].color if col else (1, 1, 1, 1)
                        ch["c"] += [round(c[0], 3), round(c[1], 3), round(c[2], 3)]
                        an = (abs(n.x), abs(n.y), abs(n.z))
                        if an[2] >= an[0] and an[2] >= an[1]:
                            uv = (p.x, p.y)
                        elif an[0] >= an[1]:
                            uv = (p.y, p.z)
                        else:
                            uv = (p.x, p.z)
                        ch["uv"] += [round(uv[0] * 2, 4), round(uv[1] * 2, 4)]
                    idx.append(k)
                # Bevel intersections can yield a duplicate triangle, rejected by UE.
                face = tuple(sorted(idx))
                if face in seen_faces or len(set(face)) < 3:
                    continue
                seen_faces.add(face)
                # Y mirror flips handedness: reverse the winding.
                ch["t"] += [idx[0], idx[2], idx[1]]
        out = {"bone": bone, "mats": mats, "chunks": []}
        for mid, ch in chunks.items():
            out["chunks"].append({"mat": mid, "v": ch["v"], "n": ch["n"], "c": ch["c"], "uv": ch["uv"], "t": ch["t"]})
            tris_total += len(ch["t"]) // 3
        with open(f"{OUT}/export/{bone}.json", "w") as fh:
            json.dump(out, fh, separators=(",", ":"))
        index.append(bone)
    with open(f"{OUT}/export/index.json", "w") as fh:
        json.dump(index, fh)
    print(f"MK9 exported {len(index)} bones, {tris_total} tris")



def mechanical_detail():
    for sign, tag in ((1, "r"), (-1, "l")):
        def panel(name, bone, outline, y, mat, thickness=.012):
            bm=bm_slab(outline,F((0,y,0)),0,thickness,.003)
            if sign<0: mirror_bm(bm)
            part(name+tag,bone,mat,bm,bevel=.002)
        sh,el,fi,hp,kn,wb=[bone+"_"+tag for bone in ("shoulder","elbow","fist","hip","knee","wing")]
        # Staggered feather shells, with an uninterrupted stripe across the top layer.
        panel("Underwing",sh,[(.3,1.83),(.47,1.94),(.632,1.712),(.665,1.59),(.44,1.72)],-.11,"plate",.059)
        panel("Scapula",sh,[(.32,1.87),(.49,1.932),(.643,1.70),(.508,1.757),(.379,1.73)],-.16,"armor",.046)
        panel("Mantle",sh,[(.237,1.831),(.32,1.977),(.477,2.028),(.61,1.931),(.706,1.76),(.519,1.823),(.342,1.761)],-.173,"armor",.067)
        panel("Stripe",sh,[(.371,1.791),(.475,2.014),(.531,1.973),(.438,1.814)],-.24,"signal",.006)
        panel("Seam",sh,[(.553,1.835),(.569,1.893),(.57,1.942),(.58,1.933),(.58,1.888),(.563,1.834)],-.24,"metal",.004)
        for x,z in ((.319,1.858),(.355,1.945),(.59,1.866)):
            part("Pin",sh,"metal",bm_cyl(Vector((sign*x,-.243,z)),.009,.01,"Y",8),bevel=.001)
        panel("Clavicle","torso",[(.041,1.706),(.088,1.822),(.262,1.894),(.241,1.771),(.094,1.644)],-.186,"armor",.065)
        panel("CollarTrim","torso",[(.06,1.696),(.095,1.77),(.249,1.872),(.235,1.82)],-.251,"metal",.006)
        for i in range(3):
            z=1.52+i*.048
            panel("Rib","torso",[(.061,z),(.147+i*.02,z+.025),(.166+i*.02,z+.065),(.079,z+.034)],-.142-i*.016,"metal",.04)
        panel("Vane",wb,[(.209,1.75),(.345,1.825),(.873,2.336),(.543,2.143),(.285,1.93)],.376,"plate",.046)
        panel("Blade",wb,[(.312,1.843),(.528,1.974),(.925,2.39),(.644,2.212)],.341,"armor",.026)
        panel("BladeTip",wb,[(.634,2.097),(.678,2.143),(.816,2.321),(.769,2.288)],.315,"signal",.005)
        # Open clevises with twin ears embracing the moving axle.
        for joint,carrier,x,y,z,r,top in ((kn,hp,.125,-.015,.722,.062,.93),(el,sh,.32,-.01,1.442,.055,1.632)):
            for dx in [-1,1]:
                xx=x+dx*(r+.012)
                fork=[(y-r,z+.012),(y-.026,z-.042),(y+.028,z-.042),(y+r,z+.012),(y+.034,top),(y-.026,top)]
                bm=bm_slab(fork,F((xx-.013,0,0),plane="YZ"),0,.026,.004)
                part("Yoke",carrier,"plate",mirror_bm(bm) if sign<0 else bm,bevel=.003)
            for d,rad,mat,width in [(0,r*.83,"metal",2*r+.064),(r+.035,r*.63,"gold",.012),(r+.043,r*.42,"frame",.009)]:
                part("Axle",joint,mat,bm_cyl(Vector((sign*(x+d),y,z)),rad,width,"X",16),bevel=.002)
        for i in range(4):
            z=.967+i*.026
            for y,mat in ((-.099,"frame"),(-.073,"metal")):
                part("Finger",fi,mat,groove_box((sign*.311,y,z),(.078,.032,.023)),bevel=.005)
        part("Thumb",fi,"plate",groove_rot((sign*.268,-.06,1.027),(.034,.052,.074),rx=-27),bevel=.007)
        panel("Greave",kn,[(.065,.375),(.105,.209),(.179,.327),(.207,.596),(.124,.685),(.071,.557)],-.129,"armor",.035)
        panel("Stripe",kn,[(.074,.465),(.184,.515),(.191,.56),(.073,.511)],-.164,"signal",.005)
        panel("HipApron","hip_"+tag,[(.025,1.32),(.19,1.32),(.22,1.13),(.18,1.07),(.035,1.10)],-.145,"armor",.025)
        panel("ApronInset","hip_"+tag,[(.06,1.26),(.16,1.26),(.17,1.16),(.06,1.16)],-.175,"plate")
        for x in (.095,.16):
            part("KneeRam"+str(x)+tag,"knee_"+tag,"metal",bm_cyl(Vector((sign*x,-.035,.72)),.014,.18),bevel=.002)
            part("KneeBoot"+str(x)+tag,"knee_"+tag,"frame",bm_cyl(Vector((sign*x,-.035,.77)),.023,.08),bevel=.002)


# ================================================================ main
build()
mechanical_detail()
apply_all()
parent_to_bones()
bake_vertex_colors()
print(f"MK9 parts: {len(PARTS)}")
if "export" in ARGS:
    export()
if "render" in ARGS:
    setup_render()
    shots = []
    pose("stance")
    shots.append(shoot("front34", (3.2, -5.4, 1.6), lens=70))
    shots.append(shoot("back34", (-3.3, 5.2, 1.9), lens=70))
    shots.append(shoot("side", (6.0, -0.3, 1.3), lens=70))
    pose("run")
    shots.append(shoot("run", (3.9, -4.6, 1.4), lens=70))
    shots.append(shoot("top", (2.4, -3.9, 6.8), target=(0, 0, 0.9), lens=70))
    sheet(shots, f"{OUT}/sheet.png")
    pose("stance")
    shoot("face", (0.5, -1.0, 2.15), target=(0, 0, 2.06), lens=60)
    print("MK9 rendered")
if "save" in ARGS:
    bpy.ops.wm.save_as_mainfile(filepath=f"{ROOT}/assets/blender/hero_kestrel.blend")
