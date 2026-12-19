# Courier Mk-9 "Stormrunner": imports the Blender-modeled hero
# (assets/blender/build_hero_mk9.py -> assets/blender/mk9/export/<bone>.json).
#
# Each JSON is one bone's armor in the rig's component frame relative to the bone
# head (cm), split by material. Rebuilt here with GeometryScript AppendBuffersToMesh,
# saved as /Game/HeroKit2/SM_<bone>, listed in Content/HeroKit/kit.txt for
# MechPawn::BuildArmor. Vertex colours carry baked AO (R) and an inverted edge mask
# (G), read by the M_Hero_* materials created here.
import json
import os
import unreal

ROOT = "/Users/xinboonchen/Projects/pulsebreak"
SRC = f"{ROOT}/assets/blender/mk9/export"
DIR = "/Game/HeroKit2"
ASSETS = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
LOG = []

# name: (base, roughness, metallic, edge tint, edge amount, edge roughness scale)
PAINT = {
    "signal": ((0.74, 0.034, 0.012), 0.33, 0.0, (0.87, 0.21, 0.08), 0.28, 0.8),
    "armor": ((0.54, 0.59, 0.6), 0.42, 0.0, (0.74, 0.77, 0.78), 0.18, 0.85),
    "plate": ((0.018, 0.035, 0.075), 0.38, 0.0, (0.08, 0.12, 0.18), 0.20, 0.85),
    "frame": ((0.012, 0.013, 0.017), 0.55, 0.5, (0.08, 0.09, 0.11), 0.5, 0.8),
    "metal": ((0.05, 0.055, 0.065), 0.30, 0.9, (0.26, 0.28, 0.32), 0.6, 0.6),
    "gold": ((0.62, 0.40, 0.12), 0.28, 1.0, (0.95, 0.78, 0.45), 0.5, 0.6),
}
EMISSIVE = {"glow": "/Game/Mech/GlowAmber", "visor": "/Game/Mech/Visor"}


def log(msg):
    LOG.append(msg)
    unreal.log("PB mk9: " + msg)


def _expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def make_paint(name, spec):
    base, rough, metal, edge, edge_amt, edge_rough = spec
    path = f"{DIR}/M_Hero_{name}"
    if ASSETS.does_asset_exist(path):
        mat = ASSETS.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            f"M_Hero_{name}", DIR, unreal.Material, unreal.MaterialFactoryNew())
    vc = _expr(mat, unreal.MaterialExpressionVertexColor, -900, 0)
    # AO: lerp(0.35, 1, R)
    ao = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -650, 120, const_a=0.19, const_b=1.0)
    MEL.connect_material_expressions(vc, "R", ao, "Alpha")
    # Edge: (1 - G) * amount
    inv = _expr(mat, unreal.MaterialExpressionOneMinus, -650, -80)
    MEL.connect_material_expressions(vc, "G", inv, "")
    amt = _expr(mat, unreal.MaterialExpressionMultiply, -500, -80, const_b=edge_amt)
    MEL.connect_material_expressions(inv, "", amt, "A")
    c_base = _expr(mat, unreal.MaterialExpressionConstant3Vector, -650, -300, constant=unreal.LinearColor(*base, 1))
    c_edge = _expr(mat, unreal.MaterialExpressionConstant3Vector, -650, -200, constant=unreal.LinearColor(*edge, 1))
    col = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, -250)
    MEL.connect_material_expressions(c_base, "", col, "A")
    MEL.connect_material_expressions(c_edge, "", col, "B")
    MEL.connect_material_expressions(amt, "", col, "Alpha")
    shaded = _expr(mat, unreal.MaterialExpressionMultiply, -200, -200)
    MEL.connect_material_expressions(col, "", shaded, "A")
    MEL.connect_material_expressions(ao, "", shaded, "B")
    MEL.connect_material_property(shaded, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rgh = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 200, const_a=rough, const_b=rough * edge_rough)
    MEL.connect_material_expressions(amt, "", rgh, "Alpha")
    MEL.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m = _expr(mat, unreal.MaterialExpressionConstant, -350, 320, r=metal)
    MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    return mat


def build_mesh(data, mats):
    dm = unreal.DynamicMesh()
    for ch in data["chunks"]:
        v, n, c, uv, t = ch["v"], ch["n"], ch["c"], ch["uv"], ch["t"]
        b = unreal.GeometryScriptSimpleMeshBuffers()
        b.vertices = [unreal.Vector(v[i], v[i + 1], v[i + 2]) for i in range(0, len(v), 3)]
        b.normals = [unreal.Vector(n[i], n[i + 1], n[i + 2]) for i in range(0, len(n), 3)]
        b.vertex_colors = [unreal.LinearColor(c[i], c[i + 1], c[i + 2], 1.0) for i in range(0, len(c), 3)]
        b.uv0 = [unreal.Vector2D(uv[i], uv[i + 1]) for i in range(0, len(uv), 2)]
        # Blender export already reversed winding for the Y mirror; DynamicMesh wants the opposite order.
        b.triangles = [unreal.IntVector(t[i], t[i + 2], t[i + 1]) for i in range(0, len(t), 3)]
        res = unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, ch["mat"])
        if isinstance(res, (tuple, list)):
            dm = res[0] if isinstance(res[0], unreal.DynamicMesh) else dm
    return dm


def save_mesh(bone, dm, materials, names):
    path = f"{DIR}/SM_{bone}"
    if ASSETS.does_asset_exist(path):
        ASSETS.delete_asset(path)
    o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    o.set_editor_property("enable_recompute_normals", False)
    o.set_editor_property("enable_recompute_tangents", True)
    o.set_editor_property("enable_nanite", False)
    o.set_editor_property("enable_collision", False)
    res = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
    sm = res[0] if isinstance(res, (tuple, list)) else res
    if sm is None:
        log(f"FAILED create {bone}")
        return None
    co = unreal.GeometryScriptCopyMeshToAssetOptions()
    for k, val in (("enable_recompute_normals", False), ("enable_recompute_tangents", True),
                   ("replace_materials", True), ("new_materials", materials),
                   ("new_material_slot_names", [unreal.Name(x) for x in names])):
        try:
            co.set_editor_property(k, val)
        except Exception as e:
            log(f"copy option {k}: {e}")
    try:
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dm, sm, co, unreal.GeometryScriptMeshWriteLOD())
    except Exception as e:
        log(f"copy_mesh_to_static_mesh {bone}: {e}")
        for i, m in enumerate(materials):
            sm.set_material(i, m)
    ASSETS.save_asset(path)
    return f"{path}.SM_{bone}"


def build():
    if not os.path.exists(f"{SRC}/index.json"):
        log("no Blender export found; keeping the Mk-8 kit")
        return LOG
    if not ASSETS.does_directory_exist(DIR):
        ASSETS.make_directory(DIR)
    lib = {k: make_paint(k, v) for k, v in PAINT.items()}
    for k, p in EMISSIVE.items():
        lib[k] = ASSETS.load_asset(p)
    bones = json.load(open(f"{SRC}/index.json"))
    lines = []
    tris = 0
    for bone in bones:
        data = json.load(open(f"{SRC}/{bone}.json"))
        try:
            dm = build_mesh(data, data["mats"])
            tris += dm.get_triangle_count() if hasattr(dm, "get_triangle_count") else 0
            path = save_mesh(bone, dm, [lib[m] for m in data["mats"]], data["mats"])
            if path:
                lines.append(f"{bone}\t{path}")
        except Exception as e:
            log(f"bone {bone} error: {e}")
    out = os.path.join(ROOT, "unreal", "Content", "HeroKit", "kit.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as fh:
        fh.write("\n".join(lines) + "\n")
    log(f"built {len(lines)}/{len(bones)} bone meshes, {tris} tris")
    return LOG
