# PulsebreakUE asset + arena setup (UnrealEditor-Cmd -run=pythonscript).
# Imports the skeletal Courier FBX, static enemy/rifle GLBs, deck PBR set;
# creates FX materials; builds /Game/Arena (dawn sky-foundry over cloud sea).
import math
import os
import random
import unreal

ROOT = "/Users/xinboonchen/Projects/pulsebreak"
SRC_FBX = os.path.join(ROOT, "unreal", "SrcAssets", "courier.fbx")
MODELS = os.path.join(ROOT, "assets", "models")
TEXTURES = os.path.join(ROOT, "assets", "textures")

EDITOR = unreal.EditorLevelLibrary
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
M = {}


def try_set(obj, names, value):
    if isinstance(names, str):
        names = [names]
    for n in names:
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            continue
    unreal.log_warning(f"PB setup: could not set any of {names}")
    return False


def import_file(path, dest, options=None, factory=None):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = dest
    task.automated = True
    task.save = True
    task.replace_existing = True
    if options is not None:
        task.options = options
    if factory is not None:
        try:
            task.factory = factory
        except Exception as e:
            unreal.log_warning(f"PB setup: factory set failed: {e}")
    TOOLS.import_asset_tasks([task])
    return [str(p) for p in task.imported_object_paths]


def import_courier():
    options = unreal.FbxImportUI()
    options.import_as_skeletal = True
    options.import_animations = True
    options.import_mesh = True
    options.import_textures = False
    options.import_materials = True
    options.create_physics_asset = False
    try_set(options.skeletal_mesh_import_data, "import_morph_targets", False)
    factory = None
    factory_cls = getattr(unreal, "FbxFactory", None)
    if factory_cls:
        try:
            factory = factory_cls()
        except Exception:
            factory = None
    paths = import_file(SRC_FBX, "/Game/Mech", options=options, factory=factory)
    info = []
    for p in paths:
        asset = ASSETS.load_asset(p)
        kind = type(asset).__name__ if asset else "None"
        extra = ""
        if isinstance(asset, unreal.SkeletalMesh):
            b = asset.get_bounds()
            extra = f" bounds_extent={b.box_extent} origin={b.origin}"
        if isinstance(asset, unreal.AnimSequence):
            extra = f" len={asset.get_play_length():.2f}s"
        info.append(f"{kind}: {p}{extra}")
        unreal.log("PB courier: " + info[-1])
    return info


def import_statics():
    out = {}
    for name in ("gunner", "charger", "bruiser", "splitter", "mite", "boss", "rifles"):
        paths = import_file(os.path.join(MODELS, name + ".glb"), f"/Game/Imported/{name}")
        meshes = [p for p in paths if isinstance(ASSETS.load_asset(p), unreal.StaticMesh)]
        out[name] = meshes
        unreal.log(f"PB static {name}: {len(meshes)} meshes")
    return out


def make_flat_material(name, color_hex_linear, roughness, metallic, emissive=None, emissive_strength=0.0):
    path = f"/Game/Materials/{name}"
    mat = ASSETS.load_asset(path)
    if not mat:
        mat = TOOLS.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    mel.delete_all_material_expressions(mat)
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -500, -100)
    c.constant = unreal.LinearColor(*color_hex_linear)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 40)
    r.r = roughness
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    m = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 140)
    m.r = metallic
    mel.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
    if emissive is not None:
        e = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -500, 260)
        e.constant = unreal.LinearColor(emissive[0] * emissive_strength,
                                         emissive[1] * emissive_strength,
                                         emissive[2] * emissive_strength)
        mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    ASSETS.save_asset(path)
    M[name] = mat
    return mat



MEL = unreal.MaterialEditingLibrary


def _expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        try_set(e, k, v)
    return e


def _link(a, b, pin, out=""):
    MEL.connect_material_expressions(a, out, b, pin)


def _fresh(name):
    path = f"/Game/Materials/{name}"
    mat = ASSETS.load_asset(path)
    if not mat:
        mat = TOOLS.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    return mat, path


def make_fx_material(name, kind):
    """Additive unlit FX. kind: 'glow' (soft sphere core) or 'ring' (plane ring/disc)."""
    mat, path = _fresh(name)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try_set(mat, "two_sided", True)
    color = _expr(mat, unreal.MaterialExpressionVectorParameter, -900, -200,
                  parameter_name="Color", default_value=unreal.LinearColor(1.0, 0.45, 0.1, 1.0))
    inten = _expr(mat, unreal.MaterialExpressionScalarParameter, -900, -60,
                  parameter_name="Intensity", default_value=4.0)
    ci = _expr(mat, unreal.MaterialExpressionMultiply, -650, -150)
    _link(color, ci, "A")
    _link(inten, ci, "B")
    if kind == "glow":
        fres = _expr(mat, unreal.MaterialExpressionFresnel, -900, 120, exponent=1.6, base_reflect_fraction=0.0)
        inv = _expr(mat, unreal.MaterialExpressionOneMinus, -700, 120)
        _link(fres, inv, "")
        mask = _expr(mat, unreal.MaterialExpressionPower, -550, 120, const_exponent=2.2)
        _link(inv, mask, "Base")
    else:
        uv = _expr(mat, unreal.MaterialExpressionTextureCoordinate, -1300, 120)
        ctr = _expr(mat, unreal.MaterialExpressionConstant2Vector, -1300, 220, r=0.5, g=0.5)
        dist = _expr(mat, unreal.MaterialExpressionDistance, -1100, 160)
        _link(uv, dist, "A")
        _link(ctr, dist, "B")
        radius = _expr(mat, unreal.MaterialExpressionScalarParameter, -1300, 340,
                       parameter_name="Radius", default_value=0.46)
        width = _expr(mat, unreal.MaterialExpressionScalarParameter, -1300, 440,
                      parameter_name="Width", default_value=0.03)
        fill = _expr(mat, unreal.MaterialExpressionScalarParameter, -1300, 540,
                     parameter_name="Fill", default_value=0.0)
        sub = _expr(mat, unreal.MaterialExpressionSubtract, -950, 200)
        _link(dist, sub, "A")
        _link(radius, sub, "B")
        ab = _expr(mat, unreal.MaterialExpressionAbs, -820, 200)
        _link(sub, ab, "")
        div = _expr(mat, unreal.MaterialExpressionDivide, -700, 200)
        _link(ab, div, "A")
        _link(width, div, "B")
        om = _expr(mat, unreal.MaterialExpressionOneMinus, -580, 200)
        _link(div, om, "")
        ring = _expr(mat, unreal.MaterialExpressionSaturate, -460, 200)
        _link(om, ring, "")
        # Inside disc (soft): saturate((radius - d) * 30) * fill * (0.35 + 0.65 * d/radius)
        inside = _expr(mat, unreal.MaterialExpressionSubtract, -950, 380)
        _link(radius, inside, "A")
        _link(dist, inside, "B")
        insk = _expr(mat, unreal.MaterialExpressionMultiply, -820, 380, const_b=30.0)
        _link(inside, insk, "A")
        insat = _expr(mat, unreal.MaterialExpressionSaturate, -700, 380)
        _link(insk, insat, "")
        grad = _expr(mat, unreal.MaterialExpressionDivide, -820, 480)
        _link(dist, grad, "A")
        _link(radius, grad, "B")
        discf = _expr(mat, unreal.MaterialExpressionMultiply, -580, 400)
        _link(insat, discf, "A")
        _link(fill, discf, "B")
        discg = _expr(mat, unreal.MaterialExpressionMultiply, -460, 420)
        _link(discf, discg, "A")
        _link(grad, discg, "B")
        mask = _expr(mat, unreal.MaterialExpressionAdd, -330, 260)
        _link(ring, mask, "A")
        _link(discg, mask, "B")
    em = _expr(mat, unreal.MaterialExpressionMultiply, -250, -60)
    _link(ci, em, "A")
    _link(mask, em, "B")
    MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M[name] = mat
    return mat


def make_hazard_material():
    """Yellow/black diagonal stripes in world space (no UV dependence)."""
    mat, path = _fresh("M_Hazard")
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1100, 0)
    mask_xy = _expr(mat, unreal.MaterialExpressionComponentMask, -950, 0, r=True, g=True, b=False, a=False)
    _link(wp, mask_xy, "")
    dot = _expr(mat, unreal.MaterialExpressionDotProduct, -800, 0)
    k = _expr(mat, unreal.MaterialExpressionConstant2Vector, -950, 120, r=0.012, g=0.012)
    _link(mask_xy, dot, "A")
    _link(k, dot, "B")
    fr = _expr(mat, unreal.MaterialExpressionFrac, -650, 0)
    _link(dot, fr, "")
    rnd = _expr(mat, unreal.MaterialExpressionRound, -520, 0)
    _link(fr, rnd, "")
    a = _expr(mat, unreal.MaterialExpressionConstant3Vector, -520, -160, constant=unreal.LinearColor(0.012, 0.010, 0.008, 1))
    b = _expr(mat, unreal.MaterialExpressionConstant3Vector, -520, 140, constant=unreal.LinearColor(0.75, 0.42, 0.03, 1))
    lerp = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 0)
    _link(a, lerp, "A")
    _link(b, lerp, "B")
    _link(rnd, lerp, "Alpha")
    MEL.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = _expr(mat, unreal.MaterialExpressionConstant, -350, 200, r=0.45)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M["M_Hazard"] = mat
    return mat


def _custom(mat, x, y, code, inputs, out=unreal.CustomMaterialOutputType.CMOT_FLOAT4):
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


def _vec4(mat, name, default, x, y):
    """Vector parameter as a float4 (RGB appended with A)."""
    p = _expr(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=default)
    ap = _expr(mat, unreal.MaterialExpressionAppendVector, x + 220, y)
    MEL.connect_material_expressions(p, "", ap, "A")
    MEL.connect_material_expressions(p, "A", ap, "B")
    return ap


UISDF_CODE = r"""
float2 p = (UV - 0.5) * Size.xy;
int shape = (int)round(Shape);
float aF = 0; float aL = 0; float aG = 0;
if (shape == 0 || shape == 5) {
  float d;
  if (shape == 0) {
    float2 h = P1.xy;
    float c = p.x < 0 ? (p.y < 0 ? P2.x : P2.w) : (p.y < 0 ? P2.y : P2.z);
    float2 q = abs(p) - h;
    d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
    float dc = (abs(p.x) / max(h.x, 1.0) * h.x + abs(p.y) - (h.x + h.y - c)) * 0.70710678;
    if (c > 0.0) d = max(d, dc);
  } else {
    d = (abs(p.x) + abs(p.y) - P1.x) * 0.70710678;
  }
  float inside = saturate(0.5 - d);
  float lm = P1.z > 0.0 ? inside * saturate(d + P1.z + 0.5) : 0.0;
  aF = inside * (1.0 - lm);
  aL = lm;
  aG = P1.w > 0.0 ? exp(-max(d, 0.0) / P1.w) * (1.0 - inside) * 0.65 : 0.0;
} else if (shape == 1) {
  float r = length(p);
  float a = atan2(p.x, -p.y) / 6.2831853; a = a < 0.0 ? a + 1.0 : a;
  float rd = abs(r - (P1.x - P1.y * 0.5)) - P1.y * 0.5;
  float rm = saturate(0.5 - rd);
  float circ = 6.2831853 * max(r, 1.0);
  float sm = 1.0;
  if (P2.x > 1.5) { float s = frac(a * P2.x); float dpx = min(s, 1.0 - s) * circ / P2.x; sm = saturate(dpx - P2.y * 0.5 + 0.5); }
  float am = saturate(min((a - P1.z) * circ, (P1.w - a) * circ) + 0.5);
  if (P1.z <= 0.0001 && P1.w >= 0.9999) am = 1.0;
  aF = rm * sm * am;
  aL = rm * sm * (1.0 - am) * P2.w;
  aG = P2.z > 0.0 ? exp(-max(rd, 0.0) / P2.z) * (1.0 - rm) * am * 0.6 : 0.0;
} else if (shape == 2) {
  float r = length(p);
  aF = pow(saturate(1.0 - r / max(P1.x, 1.0)), max(P1.y, 0.1));
} else if (shape == 3) {
  float2 v = (UV - 0.5) * 2.0;
  float k = length(v * float2(1.0, 0.82));
  aF = pow(saturate((k - P1.x) / max(P1.y - P1.x, 0.001)), max(P1.z, 0.1));
} else if (shape == 4) {
  float t = P1.x > 0.5 ? UV.y : UV.x;
  t = pow(saturate(t), max(P1.y, 0.05));
  float4 c = lerp(FillC, LineC, t);
  return float4(c.rgb, c.a);
} else if (shape == 6) {
  float2 pa = p - P1.xy; float2 ba = P1.zw - P1.xy;
  float hh = saturate(dot(pa, ba) / max(dot(ba, ba), 0.0001));
  float d = length(pa - ba * hh) - P2.x * 0.5;
  aF = saturate(0.5 - d);
  aG = P2.y > 0.0 ? exp(-max(d, 0.0) / P2.y) * (1.0 - aF) * 0.6 : 0.0;
}
float A = aF * FillC.a + aL * LineC.a + aG * (shape == 0 || shape == 5 ? LineC.a : FillC.a);
float3 C = aF * FillC.a * FillC.rgb + aL * LineC.a * LineC.rgb + aG * (shape == 0 || shape == 5 ? LineC.a * LineC.rgb : FillC.a * FillC.rgb);
C = C / max(A, 0.0001);
return float4(C, saturate(A));
"""


def make_ui_sdf():
    """Anti-aliased signed-distance UI shapes for the Canvas HUD (see PulseHUD.cpp)."""
    mat, path = _fresh("M_UISDF")
    try_set(mat, "material_domain", unreal.MaterialDomain.MD_UI)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = _expr(mat, unreal.MaterialExpressionTextureCoordinate, -1200, -300)
    size = _vec4(mat, "Size", unreal.LinearColor(100, 100, 0, 0), -1200, -180)
    p1 = _vec4(mat, "P1", unreal.LinearColor(40, 40, 0, 0), -1200, -40)
    p2 = _vec4(mat, "P2", unreal.LinearColor(0, 0, 0, 0), -1200, 100)
    fc = _vec4(mat, "FillC", unreal.LinearColor(1, 1, 1, 1), -1200, 240)
    lc = _vec4(mat, "LineC", unreal.LinearColor(1, 1, 1, 1), -1200, 380)
    shape = _expr(mat, unreal.MaterialExpressionScalarParameter, -1200, 520, parameter_name="Shape", default_value=0.0)
    c = _custom(mat, -600, 0, UISDF_CODE, ["UV", "Size", "P1", "P2", "FillC", "LineC", "Shape"])
    for src, pin in ((uv, "UV"), (size, "Size"), (p1, "P1"), (p2, "P2"), (fc, "FillC"), (lc, "LineC"), (shape, "Shape")):
        MEL.connect_material_expressions(src, "", c, pin)
    rgb = _expr(mat, unreal.MaterialExpressionComponentMask, -300, -60, r=True, g=True, b=True, a=False)
    MEL.connect_material_expressions(c, "", rgb, "")
    al = _expr(mat, unreal.MaterialExpressionComponentMask, -300, 80, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M["M_UISDF"] = mat


FBM = r"""
float n = 0.0; float amp = 0.5; float2 q = Q;
for (int i = 0; i < OCT; i++) {
  float2 ip = floor(q); float2 fp = frac(q); fp = fp * fp * (3.0 - 2.0 * fp);
  float a = frac(sin(dot(ip, float2(127.1, 311.7))) * 43758.5453);
  float b = frac(sin(dot(ip + float2(1, 0), float2(127.1, 311.7))) * 43758.5453);
  float c = frac(sin(dot(ip + float2(0, 1), float2(127.1, 311.7))) * 43758.5453);
  float e = frac(sin(dot(ip + float2(1, 1), float2(127.1, 311.7))) * 43758.5453);
  n += amp * lerp(lerp(a, b, fp.x), lerp(c, e, fp.x), fp.y);
  q = q * 2.03 + float2(1.7, 9.2); amp *= 0.5;
}
"""

SKY_CODE = r"""
float3 d = normalize(WP - Cam);
float up = d.z;
float3 zen = float3(0.012, 0.018, 0.032);
float3 hor = float3(0.07, 0.09, 0.14);
float3 col = lerp(hor, zen, saturate(up * 1.8));
float2 Q = d.xy / max(up + 0.18, 0.06) * 1.1 + float2(T * 0.006, T * 0.003);
""" + FBM.replace("OCT", "6") + r"""
float cl = smoothstep(0.38, 0.78, n);
float3 cloud = lerp(float3(0.01, 0.012, 0.02), float3(0.30, 0.36, 0.50), n * n * n);
col = lerp(col, cloud, cl * saturate(up * 4.0 + 0.6));
col += float3(1.0, 0.38, 0.12) * 0.10 * exp(-abs(up) * 18.0);
col += Flash * float3(0.55, 0.65, 1.0) * (1.5 + 9.0 * cl) * saturate(up * 3.0 + 0.4);
if (up < 0.0) col = lerp(col, float3(0.05, 0.06, 0.09), saturate(-up * 6.0));
return col;
"""

SEA_CODE = r"""
float2 Q = WP.xy * 0.00018 + float2(T * 0.01, -T * 0.006);
""" + FBM.replace("OCT", "5") + r"""
float crest = smoothstep(0.55, 0.9, n);
float3 col = lerp(float3(0.015, 0.02, 0.03), float3(0.13, 0.16, 0.21), n * n) + crest * float3(0.18, 0.22, 0.29);
col += Flash * (0.6 + 4.0 * crest) * float3(0.5, 0.62, 1.0);
return col;
"""

DECK_WET_CODE = r"""
float2 Q = WP.xy * 0.00055;
""" + FBM.replace("OCT", "4") + r"""
return smoothstep(0.42, 0.7, n);
"""


def make_storm_material(name, code, two_sided, is_sky=False):
    mat, path = _fresh(name)
    if is_sky:
        try_set(mat, "is_sky", True)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try_set(mat, "two_sided", two_sided)
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -900, -100)
    cam = _expr(mat, unreal.MaterialExpressionCameraPositionWS, -900, 0)
    flash = _expr(mat, unreal.MaterialExpressionScalarParameter, -900, 100, parameter_name="Flash", default_value=0.0)
    t = _expr(mat, unreal.MaterialExpressionTime, -900, 200)
    c = _custom(mat, -500, 0, code, ["WP", "Cam", "Flash", "T"], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for src, pin in ((wp, "WP"), (cam, "Cam"), (flash, "Flash"), (t, "T")):
        MEL.connect_material_expressions(src, "", c, pin)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M[name] = mat


def make_additive(name, rgb, strength):
    mat, path = _fresh(name)
    try_set(mat, "used_with_instanced_static_meshes", True)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    c = _expr(mat, unreal.MaterialExpressionConstant3Vector, -400, 0,
              constant=unreal.LinearColor(rgb[0] * strength, rgb[1] * strength, rgb[2] * strength, 1))
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M[name] = mat


def make_rim(name):
    """Additive fresnel rim (player-colour edge light), used as an overlay on the hero armor."""
    mat, path = _fresh(name)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    col = _expr(mat, unreal.MaterialExpressionVectorParameter, -700, -100, parameter_name="Color", default_value=unreal.LinearColor(0.25, 0.8, 1.0, 1))
    inten = _expr(mat, unreal.MaterialExpressionScalarParameter, -700, 40, parameter_name="Intensity", default_value=1.5)
    fres = _expr(mat, unreal.MaterialExpressionFresnel, -700, 160, exponent=3.0, base_reflect_fraction=0.0)
    a = _expr(mat, unreal.MaterialExpressionMultiply, -450, -40)
    _link(col, a, "A")
    _link(inten, a, "B")
    b = _expr(mat, unreal.MaterialExpressionMultiply, -250, 40)
    _link(a, b, "A")
    _link(fres, b, "B")
    MEL.connect_material_property(b, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M[name] = mat


def make_mic(name, parent, vecs=None, scalars=None):
    path = f"/Game/Materials/{name}"
    mic = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(
        name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mic, parent)
    for k, v in (vecs or {}).items():
        MEL.set_material_instance_vector_parameter_value(mic, k, v)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mic, k, v)
    MEL.update_material_instance(mic)
    ASSETS.save_asset(path)
    M[name] = mic
    return mic


XRAY_CODE = r"""
float2 uv = GetDefaultSceneTextureUV(Parameters, 14);
float2 px = View.BufferSizeAndInvSize.zw;
float3 col = SceneTextureLookup(uv, 14, false).rgb;
float cd = SceneTextureLookup(uv, 13, false).r;
float sd = SceneTextureLookup(uv, 1, false).r;
bool hero = cd < 1000000.0;
float occl = (hero && cd > sd + 25.0) ? 1.0 : 0.0;
float edge = 0.0;
if (hero) {
  for (int i = 0; i < 8; i++) {
    float a = i * 0.785398;
    float n = SceneTextureLookup(uv + float2(cos(a), sin(a)) * px * 2.5, 13, false).r;
    if (n >= 1000000.0) edge = 1.0;
  }
}
float3 storm = float3(0.36, 0.88, 1.0);
col = lerp(col, storm, occl * (0.28 + 0.62 * edge));
return col;
"""


def make_pp_xray():
    """Hero silhouette through occluders (pylons, the Guardian): reads custom depth vs scene depth."""
    mat, path = _fresh("M_PPHeroXray")
    try_set(mat, "material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    for loc in ("BL_SCENE_COLOR_AFTER_TONEMAPPING", "BL_AFTER_TONEMAPPING"):
        if hasattr(unreal.BlendableLocation, loc):
            try_set(mat, "blendable_location", getattr(unreal.BlendableLocation, loc))
            break
    ids = []
    for i, name in enumerate(("PPI_POST_PROCESS_INPUT0", "PPI_CUSTOM_DEPTH", "PPI_SCENE_DEPTH")):
        st = _expr(mat, unreal.MaterialExpressionSceneTexture, -900, -200 + i * 140)
        try_set(st, "scene_texture_id", getattr(unreal.SceneTextureId, name))
        ids.append(st)
    c = _custom(mat, -450, 0, XRAY_CODE, ["A", "B", "C"], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for st, pin in zip(ids, ("A", "B", "C")):
        MEL.connect_material_expressions(st, "Color", c, pin)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M["M_PPHeroXray"] = mat


def make_materials():
    if not ASSETS.does_directory_exist("/Game/Materials"):
        ASSETS.make_directory("/Game/Materials")
    # STORMWALL palette: dark steel world; storm cyan = player/storm, amber/crimson = hostile.
    make_flat_material("M_DarkMetal", (0.018, 0.021, 0.026, 1), 0.42, 0.85)
    make_flat_material("M_Gunmetal", (0.030, 0.034, 0.040, 1), 0.30, 0.9)
    make_flat_material("M_Rust", (0.05, 0.022, 0.014, 1), 0.55, 0.4)
    make_flat_material("M_Brass", (0.22, 0.13, 0.05, 1), 0.3, 1.0)
    make_flat_material("M_Concrete", (0.020, 0.022, 0.025, 1), 0.75, 0.0)
    make_flat_material("M_GlowAmber", (0.02, 0.01, 0.0, 1), 0.4, 0.0, (1.0, 0.48, 0.10), 5.0)
    make_flat_material("M_GlowOrange", (0.02, 0.008, 0.0, 1), 0.4, 0.0, (1.0, 0.32, 0.05), 8.0)
    make_flat_material("M_GlowWhite", (0.03, 0.03, 0.03, 1), 0.4, 0.0, (1.0, 0.95, 0.85), 2.2)
    make_flat_material("M_GlowIce", (0.01, 0.02, 0.03, 1), 0.4, 0.0, (0.55, 0.80, 1.0), 8.0)
    make_flat_material("M_GlowDim", (0.01, 0.006, 0.0, 1), 0.6, 0.0, (1.0, 0.40, 0.08), 0.5)
    make_flat_material("M_CloudSea", (0.06, 0.07, 0.085, 1), 0.95, 0.0, (0.05, 0.065, 0.085), 0.6)
    make_flat_material("M_LineStorm", (0.0, 0.01, 0.02, 1), 0.4, 0.0, (0.25, 0.80, 1.0), 9.0)
    make_flat_material("M_LineStormDim", (0.0, 0.01, 0.02, 1), 0.4, 0.0, (0.25, 0.80, 1.0), 2.2)
    make_flat_material("M_LineAmber", (0.02, 0.01, 0.0, 1), 0.4, 0.0, (1.0, 0.42, 0.06), 9.0)
    make_flat_material("M_LineAmberDim", (0.02, 0.01, 0.0, 1), 0.4, 0.0, (1.0, 0.42, 0.06), 1.6)
    make_flat_material("M_LineCrimson", (0.02, 0.0, 0.0, 1), 0.4, 0.0, (1.0, 0.05, 0.08), 14.0)
    make_flat_material("M_Sodium", (0.03, 0.02, 0.01, 1), 0.4, 0.0, (1.0, 0.62, 0.30), 18.0)
    make_flat_material("M_PanelLight", (0.02, 0.02, 0.02, 1), 0.4, 0.0, (0.80, 0.88, 1.0), 4.0)
    make_fx_material("M_FXGlow", "glow")
    make_fx_material("M_FXRing", "ring")
    make_hazard_material()
    make_ui_sdf()
    make_pp_xray()
    make_storm_material("M_StormSky", SKY_CODE, True, True)
    make_storm_material("M_StormSea", SEA_CODE, False)
    make_additive("M_Rain", (0.55, 0.65, 0.78), 0.55)
    make_rim("M_RimStorm")
    ring = M["M_FXRing"]
    make_mic("MI_FloorRingStorm", ring, {"Color": unreal.LinearColor(0.25, 0.8, 1.0, 1)},
             {"Intensity": 0.55, "Radius": 0.46, "Width": 0.0025, "Fill": 0.0})
    make_mic("MI_FloorRingStormFill", ring, {"Color": unreal.LinearColor(0.25, 0.8, 1.0, 1)},
             {"Intensity": 0.25, "Radius": 0.46, "Width": 0.002, "Fill": 0.1})
    make_mic("MI_FloorRingAmber", ring, {"Color": unreal.LinearColor(1.0, 0.42, 0.06, 1)},
             {"Intensity": 1.6, "Radius": 0.46, "Width": 0.006, "Fill": 0.0})
    make_mic("MI_FloorRingWhite", ring, {"Color": unreal.LinearColor(0.8, 0.88, 1.0, 1)},
             {"Intensity": 0.3, "Radius": 0.46, "Width": 0.003, "Fill": 0.0})


def restyle_mech():
    """STORMWALL livery for the Courier: steel-blue armor, graphite frame, gold trim, storm-cyan seams."""
    spec = {
        "Ceramic": ((0.028, 0.115, 0.155), 0.3, 0.55, None, 0),
        "WarmWhite": ((0.40, 0.43, 0.46), 0.35, 0.2, None, 0),
        "Titanium": ((0.05, 0.055, 0.065), 0.3, 0.9, None, 0),
        "Gunmetal": ((0.025, 0.028, 0.034), 0.32, 0.9, None, 0),
        "DarkFrame": ((0.012, 0.013, 0.017), 0.55, 0.5, None, 0),
        "DecalDark": ((0.015, 0.016, 0.02), 0.5, 0.2, None, 0),
        "Rubber": ((0.012, 0.012, 0.014), 0.8, 0.0, None, 0),
        "Brass": ((0.62, 0.40, 0.12), 0.3, 1.0, None, 0),
        "Copper": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.75, 1.0), 3.0),
        "GlowAmber": ((0.01, 0.02, 0.03), 0.4, 0.0, (0.25, 0.80, 1.0), 24.0),
        "GlowHot": ((0.02, 0.03, 0.04), 0.4, 0.0, (0.70, 0.95, 1.0), 14.0),
        "Visor": ((0.0, 0.01, 0.02), 0.15, 0.0, (0.30, 0.90, 1.0), 26.0),
    }
    for name, (base, rough, metal, emis, strength) in spec.items():
        path = f"/Game/Mech/{name}"
        mat = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
        if not isinstance(mat, unreal.Material):
            unreal.log_warning(f"PB mech material missing: {path}")
            continue
        MEL.delete_all_material_expressions(mat)
        try_set(mat, "used_with_skeletal_mesh", True)
        c = _expr(mat, unreal.MaterialExpressionConstant3Vector, -500, -100, constant=unreal.LinearColor(base[0], base[1], base[2], 1))
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
        r = _expr(mat, unreal.MaterialExpressionConstant, -500, 40, r=rough)
        MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
        m = _expr(mat, unreal.MaterialExpressionConstant, -500, 140, r=metal)
        MEL.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
        if emis:
            e = _expr(mat, unreal.MaterialExpressionConstant3Vector, -500, 260,
                      constant=unreal.LinearColor(emis[0] * strength, emis[1] * strength, emis[2] * strength, 1))
            MEL.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        MEL.recompile_material(mat)
        ASSETS.save_asset(path)
    unreal.log("PB mech restyled")


def make_deck_material():
    for tex in ("deck_albedo.png", "deck_normal.png", "deck_rough.png"):
        if not ASSETS.does_asset_exist("/Game/Imported/Deck/" + tex[:-4]):
            import_file(os.path.join(TEXTURES, tex), "/Game/Imported/Deck")
    alb = ASSETS.load_asset("/Game/Imported/Deck/deck_albedo")
    nrm = ASSETS.load_asset("/Game/Imported/Deck/deck_normal")
    rgh = ASSETS.load_asset("/Game/Imported/Deck/deck_rough")
    if nrm:
        nrm.set_editor_property("srgb", False)
        try:
            nrm.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        except Exception:
            pass
    if rgh:
        rgh.set_editor_property("srgb", False)
    mat, path = _fresh("M_Deck")
    # World-space planar UVs: 1 plate per 500 cm, independent of mesh scale.
    wp = _expr(mat, unreal.MaterialExpressionWorldPosition, -1300, 60)
    xy = _expr(mat, unreal.MaterialExpressionComponentMask, -1150, 60, r=True, g=True, b=False, a=False)
    _link(wp, xy, "")
    uv = _expr(mat, unreal.MaterialExpressionDivide, -1000, 60, const_b=900.0)
    _link(xy, uv, "A")

    def sample(tex, y, sampler=None):
        t = _expr(mat, unreal.MaterialExpressionTextureSample, -800, y)
        t.texture = tex
        if sampler is not None:
            t.sampler_type = sampler
        _link(uv, t, "UVs")
        return t

    # Wet mask: large soft puddle patches (procedural fbm in world space).
    wet = _custom(mat, -800, 500, DECK_WET_CODE, ["WP"], unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    MEL.connect_material_expressions(wp, "", wet, "WP")
    a = sample(alb, -160)
    flat = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -650, -200, const_b=0.35, const_alpha=0.82)
    _link(a, flat, "A", "RGB")
    tint = _expr(mat, unreal.MaterialExpressionMultiply, -550, -160)
    _link(flat, tint, "A")
    tc = _expr(mat, unreal.MaterialExpressionConstant3Vector, -800, -300, constant=unreal.LinearColor(0.076, 0.106, 0.145, 1))
    _link(tc, tint, "B")
    darker = _expr(mat, unreal.MaterialExpressionMultiply, -400, -60, const_b=0.55)
    _link(tint, darker, "A")
    base = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -250, -160)
    _link(tint, base, "A")
    _link(darker, base, "B")
    _link(wet, base, "Alpha")
    # Aircraft lift seams, recessed fasteners, maintenance lanes and deck number.
    paint = _custom(mat, -70, -220, """
float2 p=WP.xy;
float2 q=abs(frac(p/550.+.5)-.5)*550.;
float edge=max(q.x,q.y);
float bevel=1.-smoothstep(1.,3.,abs(edge-256.));
float joint=1.-smoothstep(1.,3.,abs(edge-252.));
float studs=1.-smoothstep(4.,6.,length(q-232.));
float2 lane=abs(p);
float rail=1.-smoothstep(4.,6.,abs(lane.x-1340.));
float hatch=step(1280.,lane.x)*step(lane.x,1318.)*step(.53,frac((p.y+lane.x)/84.));
float bar=step(abs(lane.x-606.),28.)*step(abs(lane.y-1630.),270.)*step(.66,frac(p.y/124.));
float2 d=float2(-p.x,p.y+1120.);
float2 n=abs(d+float2(88.,0.));
float zero=step(max(n.x/63.,n.y/113.),1.)*step(1.,max(n.x/33.,n.y/82.))*step(n.x+n.y,159.);
float seven=max(step(abs(d.y-98.),15.)*step(abs(d.x-83.),69.),step(abs(d.x-87.-.40*d.y),17.)*step(abs(d.y),96.));
float3 steel=Base*(.88+.23*step(0.5,frac((floor(p.x/550.+.5)+floor(p.y/550.+.5))*.5)));
steel*=1.+.45*bevel-.55*joint-.75*studs;
float wear=saturate(.45+Grain.r*2.4);
steel=lerp(steel,float3(.19,.117,.052),saturate(rail+hatch+bar)*wear*.76);
return lerp(steel,float3(.19,.236,.25),max(zero,seven)*wear*.7);
""", ["WP","Base","Grain"], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    _link(wp,paint,"WP")
    _link(base,paint,"Base")
    _link(a,paint,"Grain","RGB")
    MEL.connect_material_property(paint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    n = sample(nrm, 60, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    up = _expr(mat, unreal.MaterialExpressionConstant3Vector, -650, 120, constant=unreal.LinearColor(0, 0, 1, 1))
    nflat = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -450, 80, const_alpha=0.978)
    _link(n, nflat, "A", "RGB")
    _link(up, nflat, "B")
    MEL.connect_material_property(nflat, "", unreal.MaterialProperty.MP_NORMAL)
    r = sample(rgh, 240, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    dry = _expr(mat, unreal.MaterialExpressionMultiply, -550, 240, const_b=0.85)
    _link(r, dry, "A", "R")
    rr = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -300, 300, const_b=0.55)
    _link(dry, rr, "A")
    _link(wet, rr, "Alpha")
    rough = _expr(mat, unreal.MaterialExpressionLinearInterpolate, -120, 300, const_b=.70, const_alpha=.54)
    _link(rr, rough, "A")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal = _expr(mat, unreal.MaterialExpressionConstant, -550, 380, r=0.22)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(mat)
    ASSETS.save_asset(path)
    M["M_Deck"] = mat
    return mat


def import_audio():
    names = ("absorb", "armor_impact", "boss", "core", "dash", "defeat", "guardian_break", "hit",
             "kill", "kinetic_fire", "machine_break", "pulse", "pulse_resonance", "ready", "shoot",
             "upgrade", "victory", "warning", "weapon_install", "music_pressure", "music_foundry")
    if not ASSETS.does_directory_exist("/Game/Audio"):
        ASSETS.make_directory("/Game/Audio")
    n = 0
    for name in names:
        src = os.path.join(ROOT, "assets", "audio", name + ".wav")
        if os.path.exists(src) and not ASSETS.does_asset_exist("/Game/Audio/" + name):
            import_file(src, "/Game/Audio")
            n += 1
    unreal.log(f"PB audio: imported {n}")


def spawn(shape, label, loc, scale, mat=None, rot=None, shadow=True, tags=None):
    a = EDITOR.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot or unreal.Rotator(0, 0, 0))
    a.set_actor_label(label)
    a.static_mesh_component.set_static_mesh(ASSETS.load_asset(f"/Engine/BasicShapes/{shape}"))
    a.set_actor_scale3d(scale)
    if mat is not None:
        a.static_mesh_component.set_material(0, mat)
    a.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    if not shadow:
        a.static_mesh_component.set_cast_shadow(False)
    if tags:
        a.set_editor_property("tags", [unreal.Name(t) for t in tags])
    return a


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def point_light(loc, color, intensity, radius, shadows=False):
    pl = EDITOR.spawn_actor_from_class(unreal.PointLight, loc)
    lc = pl.light_component
    lc.set_mobility(unreal.ComponentMobility.MOVABLE)
    try_set(lc, "intensity_units", unreal.LightUnits.CANDELAS)
    lc.set_editor_property("intensity", intensity)
    lc.set_editor_property("attenuation_radius", radius)
    lc.set_editor_property("light_color", unreal.Color(r=color[0], g=color[1], b=color[2]))
    lc.set_editor_property("cast_shadows", shadows)
    try_set(lc, "volumetric_scattering_intensity", 2.5)
    return pl


def floor_ring(label, x, y, radius, mic, z=1.0):
    spawn("Plane", label, unreal.Vector(x, y, z), unreal.Vector(radius / 46.0, radius / 46.0, 1), M[mic], shadow=False)


HALF = 2200.0  # playable half-extent (cm); deck is a 44 m square

SODIUM = (255, 150, 70)
STORM = (110, 210, 255)


def build_arena(deck_mat):
    if ASSETS.does_asset_exist("/Game/Arena"):
        EDITOR.load_level("/Game/Arena")
        for actor in list(EDITOR.get_all_level_actors()):
            EDITOR.destroy_actor(actor)
    else:
        EDITOR.new_level("/Game/Arena")
    D, G, H = M["M_DarkMetal"], M["M_Gunmetal"], M["M_Hazard"]
    LS, LSD, LA, LC = M["M_LineStorm"], M["M_LineStormDim"], M["M_LineAmber"], M["M_LineCrimson"]
    SOD, PAN = M["M_Sodium"], M["M_PanelLight"]
    S = HALF / 100.0
    rng = random.Random(11)

    # ---- Deck slab, lip and under-structure (the deck hangs over a storm sea).
    spawn("Cube", "Deck", unreal.Vector(0, 0, -40), unreal.Vector(S * 2 + 0.6, S * 2 + 0.6, 0.8), deck_mat)
    spawn("Cube", "DeckLip", unreal.Vector(0, 0, -120), unreal.Vector(S * 2 + 1.6, S * 2 + 1.6, 1.2), G)
    spawn("Cube", "DeckUnder", unreal.Vector(0, 0, -420), unreal.Vector(S * 2 - 3, S * 2 - 3, 5.0), D)
    spawn("Cube", "DeckKeel", unreal.Vector(0, 0, -1400), unreal.Vector(S * 1.1, S * 1.1, 18), G)
    for i in range(16):
        a = i / 16.0 * math.tau
        spawn("Cube", f"Strut{i}", unreal.Vector(math.cos(a) * 1500, math.sin(a) * 1500, -1300),
              unreal.Vector(0.8, 0.8, 18), D, rot(yaw=math.degrees(a), pitch=18))
        if i % 2 == 0:
            spawn("Cube", f"StrutLamp{i}", unreal.Vector(math.cos(a) * 2150, math.sin(a) * 2150, -330),
                  unreal.Vector(0.5, 0.5, 0.5), LC, shadow=False)

    # ---- Painted guidance: storm rings + amber lane chevrons (all flush, crisp).
    floor_ring("RingCore", 0, 0, 900, "MI_FloorRingStorm")
    floor_ring("RingCoreFill", 0, 0, 900, "MI_FloorRingStormFill", 0.8)
    floor_ring("RingInner", 0, 0, 380, "MI_FloorRingWhite")
    for i in range(24):
        a = i / 24.0 * math.tau
        spawn("Cube", f"RingTick{i}", unreal.Vector(math.cos(a) * 960, math.sin(a) * 960, 0.6),
              unreal.Vector(0.9 if i % 6 == 0 else 0.45, 0.06, 0.01), LSD, rot(yaw=math.degrees(a)), shadow=False)
    for side, (dx, dy) in enumerate(((0, 1), (0, -1), (1, 0), (-1, 0))):
        yaw = math.degrees(math.atan2(dy, dx))
        for k in range(4):
            dist = HALF - 260 - k * 170
            cx, cy = dx * dist, dy * dist
            for s in (-1, 1):
                ang = yaw + s * 50
                off_x = -dx * 30 + math.cos(math.radians(yaw + 90)) * s * 60
                off_y = -dy * 30 + math.sin(math.radians(yaw + 90)) * s * 60
                spawn("Cube", f"Chevron{side}_{k}_{s}", unreal.Vector(cx + off_x, cy + off_y, 0.7),
                      unreal.Vector(1.0, 0.12, 0.01), M["M_LineAmberDim"], rot(yaw=ang), shadow=False)
    # Plate seams: dark recessed lines on a 550 cm grid (break the floor into plates).
    for k in range(-3, 4):
        t = k * 550.0 + 275.0
        if abs(t) > HALF - 50:
            continue
        spawn("Cube", f"SeamX{k}", unreal.Vector(t, 0, 0.3), unreal.Vector(0.05, S * 2 - 1, 0.01), D, shadow=False)
        spawn("Cube", f"SeamY{k}", unreal.Vector(0, t, 0.3), unreal.Vector(S * 2 - 1, 0.05, 0.01), D, shadow=False)
    # Floor grates with an amber under-glow.
    for i, (x, y) in enumerate(((-1350, 1150), (1450, -1150), (-1500, -1300), (1300, 1300))):
        spawn("Cube", f"Grate{i}", unreal.Vector(x, y, 0.4), unreal.Vector(3.2, 1.6, 0.01), D, shadow=False)
        for k in range(6):
            spawn("Cube", f"GrateSlit{i}_{k}", unreal.Vector(x - 135 + k * 54, y, 0.9),
                  unreal.Vector(0.14, 1.3, 0.01), M["M_GlowDim"], shadow=False)

    # ---- Perimeter: low armored wall, amber edge strip, beacon posts, sodium masts.
    for side, (x, y, sx, sy) in enumerate(((0, HALF + 60, S * 2 + 2.4, 0.5), (0, -HALF - 60, S * 2 + 2.4, 0.5),
                                           (HALF + 60, 0, 0.5, S * 2 + 2.4), (-HALF - 60, 0, 0.5, S * 2 + 2.4))):
        spawn("Cube", f"Wall{side}", unreal.Vector(x, y, 40), unreal.Vector(sx, sy, 0.9), G)
        spawn("Cube", f"WallStrip{side}", unreal.Vector(x, y, 86), unreal.Vector(sx + 0.02, sy + 0.02, 0.05), LA, shadow=False)
        ix = (x - (30 if x > 0 else -30)) if x else 0
        iy = (y - (30 if y > 0 else -30)) if y else 0
        spawn("Cube", f"EdgeGlow{side}", unreal.Vector(ix, iy, 0.8),
              unreal.Vector(sx if x == 0 else 0.08, sy if y == 0 else 0.08, 0.01), LSD, shadow=False)
    for i in range(-4, 5):
        t = i * HALF / 4.4
        for j, (x, y) in enumerate(((t, HALF + 60), (t, -HALF - 60), (HALF + 60, t), (-HALF - 60, t))):
            spawn("Cube", f"Post{i}_{j}", unreal.Vector(x, y, 70), unreal.Vector(0.22, 0.22, 1.4), D)
            spawn("Cube", f"PostBeacon{i}_{j}", unreal.Vector(x, y, 142), unreal.Vector(0.18, 0.18, 0.08), LC, shadow=False)
    for i, (x, y) in enumerate(((HALF + 200, HALF + 200), (-HALF - 200, HALF + 200), (HALF + 200, -HALF - 200), (-HALF - 200, -HALF - 200),
                                (0, HALF + 260), (0, -HALF - 260), (HALF + 260, 0), (-HALF - 260, 0))):
        h = 900 if i < 4 else 650
        spawn("Cylinder", f"Mast{i}", unreal.Vector(x, y, h / 2), unreal.Vector(0.5, 0.5, h / 100.0), D)
        ax, ay = -math.copysign(1, x) * (140 if x else 0), -math.copysign(1, y) * (140 if y else 0)
        spawn("Cube", f"MastArm{i}", unreal.Vector(x + ax * 0.5, y + ay * 0.5, h), unreal.Vector(1.8 if x else 0.3, 1.8 if y else 0.3, 0.2), D)
        spawn("Cube", f"MastLamp{i}", unreal.Vector(x + ax, y + ay, h - 18), unreal.Vector(0.9, 0.9, 0.12), SOD, shadow=False)
        point_light(unreal.Vector(x + ax * 1.6, y + ay * 1.6, h - 80), SODIUM, 4000.0 if i < 4 else 2600.0, 2800.0)

    # ---- Solid cover (mirrors PB::Obstacles in Source/PulsebreakUE/PulseTypes.h).
    for i, (x, y) in enumerate(((-1000, 700), (1000, 700), (-1000, -700), (1000, -700))):
        spawn("Cylinder", f"CapBase{i}", unreal.Vector(x, y, 18), unreal.Vector(3.0, 3.0, 0.36), D)
        spawn("Cylinder", f"CapBody{i}", unreal.Vector(x, y, 105), unreal.Vector(2.3, 2.3, 1.9), G)
        for k, z in enumerate((60, 110, 160)):
            spawn("Cylinder", f"CapCoil{i}_{k}", unreal.Vector(x, y, z), unreal.Vector(2.42, 2.42, 0.06), LSD, shadow=False)
        spawn("Cylinder", f"CapTop{i}", unreal.Vector(x, y, 205), unreal.Vector(2.6, 2.6, 0.16), D)
        spawn("Cylinder", f"CapCore{i}", unreal.Vector(x, y, 218), unreal.Vector(1.0, 1.0, 0.12), LSD, shadow=False)
        for k in range(4):
            a = k * math.pi / 2 + math.pi / 4
            spawn("Cube", f"CapRib{i}_{k}", unreal.Vector(x + math.cos(a) * 118, y + math.sin(a) * 118, 105),
                  unreal.Vector(0.22, 0.22, 2.0), D, rot(yaw=math.degrees(a)))
        floor_ring(f"CapRing{i}", x, y, 200, "MI_FloorRingWhite")
        point_light(unreal.Vector(x + 160, y - 160, 260), STORM, 90.0, 1000.0)
    for i, (x, y, hx, hy) in enumerate(((-1650, 0, 60, 260), (1650, 0, 60, 260), (0, 1500, 260, 60))):
        spawn("Cube", f"Barricade{i}", unreal.Vector(x, y, 62), unreal.Vector(hx / 50.0, hy / 50.0, 1.24), G)
        spawn("Cube", f"BarricadeCap{i}", unreal.Vector(x, y, 128), unreal.Vector(hx / 50.0 + 0.08, hy / 50.0 + 0.08, 0.08), D)
        spawn("Cube", f"BarricadeStrip{i}", unreal.Vector(x, y, 104), unreal.Vector(hx / 50.0 + 0.03, hy / 50.0 + 0.03, 0.05), LA, shadow=False)
        spawn("Cube", f"BarricadeHaz{i}", unreal.Vector(x, y, 30), unreal.Vector(hx / 50.0 + 0.02, hy / 50.0 + 0.02, 0.3), H)
        point_light(unreal.Vector(x, y, 300), SODIUM, 300.0, 800.0)

    # ---- Beyond the deck: storm sea far below, gantry wrecks, a ring of distant towers.
    spawn("Plane", "StormSea", unreal.Vector(0, 0, -4200), unreal.Vector(2400, 2400, 1), M["M_StormSea"], shadow=False, tags=["PB_Flash"])
    spawn("Sphere", "StormSky", unreal.Vector(0, 0, 0), unreal.Vector(1600, 1600, 1600), M["M_StormSky"], shadow=False, tags=["PB_Flash"])
    for i in range(22):
        a = i / 22.0 * math.tau + rng.uniform(-0.08, 0.08)
        dist = rng.uniform(14000, 26000)
        x, y = math.cos(a) * dist, math.sin(a) * dist
        h = rng.uniform(3000, 9000)
        w = rng.uniform(5, 12)
        spawn("Cube", f"Tower{i}", unreal.Vector(x, y, h / 2 - 4000), unreal.Vector(w, w * rng.uniform(0.7, 1.4), h / 100.0), D,
              rot(yaw=rng.uniform(0, 90)), shadow=False)
        spawn("Cube", f"TowerBeacon{i}", unreal.Vector(x, y, h - 3990), unreal.Vector(0.7, 0.7, 0.4), LC, shadow=False)
        for k in range(rng.randint(2, 5)):
            spawn("Cube", f"TowerWin{i}_{k}", unreal.Vector(x, y, h - 4400 - k * rng.uniform(500, 900)),
                  unreal.Vector(w * 1.01, w * 0.3, 0.12), SOD if rng.random() < 0.6 else PAN, rot(yaw=rng.uniform(0, 90)), shadow=False)
    # Mid-distance gantry arms reaching toward the deck (visible at the frame edges).
    for i, (x, y, yaw) in enumerate(((HALF + 1500, 900, 0), (-HALF - 1500, -600, 180), (500, HALF + 1700, 90), (-700, -HALF - 1700, 270))):
        spawn("Cube", f"Gantry{i}", unreal.Vector(x, y, -500), unreal.Vector(26, 3.2, 3.0), G, rot(yaw=yaw))
        spawn("Cube", f"GantryLeg{i}", unreal.Vector(x + math.cos(math.radians(yaw)) * 900, y + math.sin(math.radians(yaw)) * 900, -2400),
              unreal.Vector(3.0, 3.0, 38), D)
        spawn("Cube", f"GantryLights{i}", unreal.Vector(x, y, -340), unreal.Vector(24, 0.12, 0.08), LA, rot(yaw=yaw), shadow=False)
    # Bridge to the south (where the courier arrives from) with storm-cyan guide lights.
    spawn("Cube", "Bridge", unreal.Vector(0, -HALF - 1400, -40), unreal.Vector(8, 26, 0.8), deck_mat)
    for side in (-1, 1):
        spawn("Cube", f"BridgeRail{side}", unreal.Vector(side * 420, -HALF - 1400, 30), unreal.Vector(0.2, 26, 0.2), G)
        spawn("Cube", f"BridgeGlow{side}", unreal.Vector(side * 380, -HALF - 1400, 2), unreal.Vector(0.06, 26, 0.02), LS, shadow=False)

    # ---- Lighting: cold moonlight key, storm sky fill, sodium + storm practicals.
    moon = EDITOR.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 900), rot(yaw=-125.0, pitch=-52.0))
    moon.set_actor_label("Moon")
    moon.set_editor_property("tags", [unreal.Name("PB_Moon")])
    mc = moon.light_component
    mc.set_mobility(unreal.ComponentMobility.MOVABLE)
    mc.set_editor_property("intensity", 8.0)
    mc.set_editor_property("light_color", unreal.Color(r=175, g=188, b=220))
    try_set(mc, "volumetric_scattering_intensity", 0.6)
    sky_light = EDITOR.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
    sky_light.set_actor_label("SkyLight")
    sky_light.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)
    try_set(sky_light.light_component, "intensity", 1.0)
    fog = EDITOR.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -900))
    fog.set_actor_label("Fog")
    fc = fog.component
    try_set(fc, "fog_density", 0.012)
    try_set(fc, ["fog_inscattering_color", "fog_inscattering_luminance"], unreal.LinearColor(0.012, 0.017, 0.028, 1.0))
    try_set(fc, "fog_height_falloff", 0.12)
    try_set(fc, "fog_cutoff_distance", 60000.0)
    try_set(fc, ["enable_volumetric_fog", "volumetric_fog"], True)
    try_set(fc, "volumetric_fog_scattering_distribution", 0.55)
    try_set(fc, "volumetric_fog_extinction_scale", 0.35)
    pp = EDITOR.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("Post")
    try_set(pp, "unbound", True)
    s = pp.settings
    for k, v in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM),
                 ("auto_exposure_bias", 0.0),
                 ("auto_exposure_min_brightness", 1.6), ("auto_exposure_max_brightness", 1.6),
                 ("bloom_intensity", 1.1), ("bloom_threshold", 0.9),
                 ("vignette_intensity", 0.6),
                 ("scene_fringe_intensity", 0.35),
                 ("film_grain_intensity", 0.18),
                 ("color_saturation", unreal.Vector4(1.04, 1.04, 1.04, 1.0)),
                 ("color_contrast", unreal.Vector4(1.10, 1.10, 1.10, 1.0)),
                 ("color_gain_shadows", unreal.Vector4(0.90, 0.98, 1.12, 1.0)),
                 ("color_gain_highlights", unreal.Vector4(1.06, 1.0, 0.94, 1.0)),
                 ("film_toe", 0.58),
                 ("lens_flare_intensity", 0.0)):
        try_set(s, "override_" + k, True)
        try_set(s, k, v)
    wb = unreal.WeightedBlendable()
    wb.set_editor_property("weight", 1.0)
    wb.set_editor_property("object", M["M_PPHeroXray"])
    try_set(s, "weighted_blendables", unreal.WeightedBlendables(array=[wb]))
    pp.set_editor_property("settings", s)

    start = EDITOR.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, -900, 140), rot(yaw=90))
    start.set_actor_label("PlayerStart")
    EDITOR.save_current_level()


def write_manifest():
    # Runtime -game registry scans race BeginPlay; gameplay loads parts by
    # explicit path from this manifest instead of querying the registry.
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    lines = []
    for data in reg.get_assets_by_path("/Game/Imported", recursive=True):
        try:
            cls = str(data.asset_class_path.asset_name)
        except Exception:
            continue
        if cls != "StaticMesh":
            continue
        path = f"{data.package_name}.{data.asset_name}"
        parts = path.split("/")
        if len(parts) > 3:
            lines.append(f"{parts[3]}\t{path}")
    out = os.path.join(ROOT, "unreal", "Content", "Imported", "manifest.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as fh:
        fh.write("\n".join(sorted(set(lines))) + "\n")
    unreal.log(f"PB manifest: {len(lines)} parts -> {out}")



def main():
    for d in ("/Game/Mech", "/Game/Imported", "/Game/Materials"):
        if not ASSETS.does_directory_exist(d):
            ASSETS.make_directory(d)
    _skip = ASSETS.does_asset_exist("/Game/Mech/courier")
    courier_info = ["skipped (already imported)"] if _skip else import_courier()
    statics = {} if _skip else import_statics()
    make_materials()
    restyle_mech()
    deck_mat = make_deck_material()
    import_audio()
    try:
        import importlib, sys
        sys.path.insert(0, os.path.join(ROOT, "unreal", "Content", "Python"))
        import hero_kit
        importlib.reload(hero_kit)
        import restyle_foes
        importlib.reload(restyle_foes)
        restyle_foes.run()
        # Mk-9: the Blender-modeled hero (falls back to the Mk-8 Geometry Script kit).
        import hero_kit_mk9
        importlib.reload(hero_kit_mk9)
        mk9 = hero_kit_mk9.build()
        if any("built" in l and not l.startswith("built 0/") for l in mk9):
            for line in mk9:
                unreal.log("PB kit: " + line)
        else:
            for line in hero_kit.build():
                unreal.log("PB kit: " + line)
    except Exception as e:
        unreal.log_error(f"PB kit failed: {e}")
    build_arena(deck_mat)
    ASSETS.save_directory("/Game")
    write_manifest()
    with open(os.path.join(ROOT, "unreal", "Saved", "setup_done.txt"), "w") as fh:
        fh.write("PB SETUP DONE\n")
        fh.write("\n".join(courier_info) + "\n")
    unreal.log("PB SETUP DONE")


main()
