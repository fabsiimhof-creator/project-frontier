# -*- coding: utf-8 -*-
"""Import von Texturen/Sounds und Aufbau der Materialien fuer Project Frontier."""
import os
import unreal

VERSION = "1"
ROOT = "/Game/Frontier"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceAssets")
STAMP = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "FrontierImport.txt")

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty

MATERIALS = ["M_Bark", "M_Birch", "M_Needles", "M_Leaves", "M_Grass", "M_Fern", "M_Rock", "M_Wood", "M_Endgrain",
             "M_Shingle", "M_Skin", "M_Cloth", "M_Rope", "M_Plain", "M_Flame", "M_Water", "M_Ground", "M_GhostOk", "M_GhostBad"]

problems = []


def is_needed():
    if not all(EAL.does_asset_exist("%s/Materials/%s" % (ROOT, m)) for m in MATERIALS):
        return True
    try:
        with open(STAMP) as f:
            return f.read().strip() != VERSION
    except OSError:
        return True


def _set(obj, **props):
    """Setzt Eigenschaften einzeln: fehlt eine in einer Engine-Version, laeuft der Rest weiter."""
    for name, value in props.items():
        try:
            obj.set_editor_property(name, value)
        except Exception as e:  # noqa
            problems.append("%s.%s: %s" % (obj.get_class().get_name(), name, e))


# ------------------------------------------------------------------ Import

def _import_folder(folder, dest):
    tasks = []
    src = os.path.join(SOURCE, folder)
    for name in sorted(os.listdir(src)):
        base, ext = os.path.splitext(name)
        if ext.lower() not in (".png", ".wav"):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(src, name))
        t.set_editor_property("destination_path", "%s/%s" % (ROOT, dest))
        t.set_editor_property("destination_name", base)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    result = []
    for t in tasks:
        name = t.get_editor_property("destination_name")
        asset = EAL.load_asset("%s/%s/%s" % (ROOT, dest, name))
        if asset is None:
            problems.append("Import fehlgeschlagen: " + name)
        else:
            result.append((name, asset))
    return result


def _import_all():
    for name, tex in _import_folder("Textures", "Textures"):
        if name.endswith("_N"):
            _set(tex, compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP, srgb=False,
                 lod_group=unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif name in ("T_Needles_D", "T_Leaves_D", "T_Grass_D", "T_Fern_D"):
            # Blaetter sollen in der Ferne nicht duenner werden.
            _set(tex, do_scale_mips_for_alpha_coverage=True, alpha_coverage_thresholds=unreal.Vector4(0.0, 0.0, 0.0, 0.4))
        EAL.save_loaded_asset(tex, False)
    for name, tex in _import_folder("Icons", "Icons"):
        _set(tex, lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
             compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        EAL.save_loaded_asset(tex, False)
    for name, wav in _import_folder("Audio", "Audio"):
        _set(wav, looping=name in ("S_ForestDay", "S_ForestNight", "S_River", "S_Fire"))
        EAL.save_loaded_asset(wav, False)


# ------------------------------------------------------------------ Material-Baukasten

class Graph(object):
    """Kleine Hilfe, um Materialknoten lesbar zu verbinden."""

    def __init__(self, name):
        path = "%s/Materials/%s" % (ROOT, name)
        self.name = name
        if EAL.does_asset_exist(path):
            self.mat = EAL.load_asset(path)
            MEL.delete_all_material_expressions(self.mat)
        else:
            self.mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
        self.x = -1600
        self.y = -600

    def node(self, cls, **props):
        n = MEL.create_material_expression(self.mat, cls, self.x, self.y)
        self.y += 170
        if self.y > 900:
            self.y = -600
            self.x += 260
        _set(n, **props)
        return n

    def link(self, src, dst, *pins):
        """src = Knoten oder (Knoten, Ausgang). pins = moegliche Namen des Eingangs."""
        node, out = src if isinstance(src, tuple) else (src, "")
        for pin in pins:
            if MEL.connect_material_expressions(node, out, dst, pin):
                return
        problems.append("%s: Eingang %s nicht verbunden" % (self.name, "/".join(pins)))

    def out(self, src, prop):
        node, name = src if isinstance(src, tuple) else (src, "")
        if not MEL.connect_material_property(node, name, prop):
            problems.append("%s: Ausgang %s nicht verbunden" % (self.name, prop))

    def const(self, v):
        return self.node(unreal.MaterialExpressionConstant, r=v)

    def color(self, r, g, b):
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(r, g, b, 1.0))

    def tex(self, name, normal=False, uv=None):
        kind = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        n = self.node(unreal.MaterialExpressionTextureSample, texture=EAL.load_asset("%s/Textures/%s" % (ROOT, name)), sampler_type=kind)
        if uv is not None:
            self.link(uv, n, "UVs", "Coordinates", "")
        return n, "RGB"

    def mul(self, a, b):
        n = self.node(unreal.MaterialExpressionMultiply)
        self.link(a, n, "A")
        if isinstance(b, (int, float)):
            _set(n, const_b=float(b))
        else:
            self.link(b, n, "B")
        return n

    def add(self, a, b):
        n = self.node(unreal.MaterialExpressionAdd)
        self.link(a, n, "A")
        self.link(b, n, "B")
        return n

    def lerp(self, a, b, alpha):
        n = self.node(unreal.MaterialExpressionLinearInterpolate)
        self.link(a, n, "A")
        self.link(b, n, "B")
        self.link(alpha, n, "Alpha")
        return n

    def vertex_tint(self):
        # Static Meshes speichern Vertexfarben sRGB-kodiert, deshalb hoch 2.2.
        p = self.node(unreal.MaterialExpressionPower, const_exponent=2.2)
        self.link(self.node(unreal.MaterialExpressionVertexColor), p, "Base", "")
        return p

    def finish(self, instanced=True):
        if instanced:
            _set(self.mat, used_with_instanced_static_meshes=True)
        MEL.layout_material_expressions(self.mat)
        MEL.recompile_material(self.mat)
        EAL.save_loaded_asset(self.mat, False)


def _surface(name, roughness, normal=True, bright=1.0, specular=0.35):
    g = Graph("M_" + name)
    base = g.mul(g.mul(g.tex("T_%s_D" % name), g.vertex_tint()), bright)
    g.out(base, MP.MP_BASE_COLOR)
    if normal:
        g.out(g.tex("T_%s_N" % name, True), MP.MP_NORMAL)
    g.out(g.const(roughness), MP.MP_ROUGHNESS)
    g.out(g.const(specular), MP.MP_SPECULAR)
    g.finish()


def _foliage(name, bright, wind):
    g = Graph("M_" + name)
    _set(g.mat, blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=0.35,
         shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    t = g.tex("T_%s_D" % name)
    base = g.mul(g.mul(t, g.vertex_tint()), bright)
    g.out(base, MP.MP_BASE_COLOR)
    g.out(g.mul(base, 0.75), MP.MP_SUBSURFACE_COLOR)
    g.out((t[0], "A"), MP.MP_OPACITY_MASK)
    g.out(g.const(0.75), MP.MP_ROUGHNESS)
    g.out(g.const(0.2), MP.MP_SPECULAR)
    if wind > 0.0:
        # Wind: Sinus aus Zeit und Weltposition, Spitze (Vertex-Alpha = 1) bewegt sich am staerksten.
        pos = g.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
        g.link(g.node(unreal.MaterialExpressionWorldPosition), pos, "Input", "")
        phase = g.add(g.mul(g.node(unreal.MaterialExpressionTime), 0.32), g.mul(pos, 0.0013))
        sine = g.node(unreal.MaterialExpressionSine)
        g.link(phase, sine, "Input", "")
        sway = g.mul(g.mul(sine, (g.node(unreal.MaterialExpressionVertexColor), "A")), wind)
        g.out(g.mul(sway, g.color(1.0, 0.6, 0.0)), MP.MP_WORLD_POSITION_OFFSET)
    g.finish()


def _ground():
    g = Graph("M_Ground")
    vc = g.node(unreal.MaterialExpressionVertexColor)
    col = g.tex("T_GroundGrass_D")
    nrm = g.tex("T_GroundGrass_N", True)
    for channel, layer in (("R", "GroundDirt"), ("G", "Rock"), ("B", "GroundShore")):
        col = g.lerp(col, g.tex("T_%s_D" % layer), (vc, channel))
        nrm = g.lerp(nrm, g.tex("T_%s_N" % layer, True), (vc, channel))
    g.out(g.mul(g.mul(col, (vc, "A")), 1.35), MP.MP_BASE_COLOR)
    g.out(nrm, MP.MP_NORMAL)
    g.out(g.const(0.92), MP.MP_ROUGHNESS)
    g.out(g.const(0.2), MP.MP_SPECULAR)
    g.finish(False)


def _water():
    g = Graph("M_Water")
    _set(g.mat, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True,
         translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, screen_space_reflections=True)
    waves = []
    for tiling, sx, sy in ((1.0, 0.012, 0.045), (2.3, -0.02, 0.03)):
        pan = g.node(unreal.MaterialExpressionPanner, speed_x=sx, speed_y=sy)
        g.link(g.node(unreal.MaterialExpressionTextureCoordinate, u_tiling=tiling, v_tiling=tiling), pan, "Coordinate", "")
        waves.append(g.tex("T_Water_N", True, pan))
    flat = g.mul(g.add(waves[0], waves[1]), g.color(0.22, 0.22, 1.0))
    g.out(flat, MP.MP_NORMAL)
    g.out(g.color(0.012, 0.045, 0.045), MP.MP_BASE_COLOR)
    g.out(g.const(0.06), MP.MP_ROUGHNESS)
    g.out(g.const(0.9), MP.MP_SPECULAR)
    g.out(g.node(unreal.MaterialExpressionDepthFade, opacity_default=0.86, fade_distance_default=110.0), MP.MP_OPACITY)
    g.finish(False)


def _plain():
    g = Graph("M_Plain")
    tint = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    g.out(g.mul(g.vertex_tint(), tint), MP.MP_BASE_COLOR)
    g.out(g.const(0.65), MP.MP_ROUGHNESS)
    g.finish()


def _glow(name, color, opacity):
    g = Graph("M_" + name)
    _set(g.mat, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    g.out(g.color(*color), MP.MP_EMISSIVE_COLOR)
    g.out(g.const(opacity), MP.MP_OPACITY)
    g.finish(False)


# ------------------------------------------------------------------ Ablauf

def run():
    del problems[:]
    # Jeder Schritt laeuft fuer sich: scheitert einer, entstehen die anderen trotzdem.
    steps = [
        ("Texturen, Icons und Sounds importieren", _import_all),
        ("Rinde", lambda: _surface("Bark", 0.95, bright=1.2)),
        ("Birkenrinde", lambda: _surface("Birch", 0.8)),
        ("Nadeln", lambda: _foliage("Needles", 1.7, 0.0)),
        ("Laub", lambda: _foliage("Leaves", 1.6, 0.0)),
        ("Gras", lambda: _foliage("Grass", 1.5, 7.0)),
        ("Farn", lambda: _foliage("Fern", 1.4, 5.0)),
        ("Fels", lambda: _surface("Rock", 0.9)),
        ("Holz", lambda: _surface("Wood", 0.8)),
        ("Stirnholz", lambda: _surface("Endgrain", 0.85, False)),
        ("Schindeln", lambda: _surface("Shingle", 0.92)),
        ("Haut", lambda: _surface("Skin", 0.55, bright=0.95, specular=0.4)),
        ("Stoff", lambda: _surface("Cloth", 0.95)),
        ("Seil", lambda: _surface("Rope", 0.95)),
        ("Boden", _ground),
        ("Wasser", _water),
        ("Farben", _plain),
        ("Feuer", lambda: _glow("Flame", (14.0, 4.2, 0.5), 0.75)),
        ("Bauvorschau gueltig", lambda: _glow("GhostOk", (0.08, 0.75, 0.16), 0.38)),
        ("Bauvorschau ungueltig", lambda: _glow("GhostBad", (0.95, 0.06, 0.03), 0.38)),
    ]
    with unreal.ScopedSlowTask(len(steps), "Project Frontier wird eingerichtet") as task:
        task.make_dialog(False)
        for label, action in steps:
            task.enter_progress_frame(1, "Project Frontier: " + label)
            try:
                action()
            except Exception as e:  # noqa
                problems.append("%s: %s" % (label, e))
    EAL.save_directory(ROOT, False, True)

    for p in problems:
        unreal.log_warning("Frontier-Import: " + p)
    missing = [m for m in MATERIALS if not EAL.does_asset_exist("%s/Materials/%s" % (ROOT, m))]
    if missing:
        text = u"Diese Materialien fehlen noch: %s\n\nDetails im Output Log unter 'Frontier-Import'. Das Spiel l\u00e4uft trotzdem, dort nur einfarbig." % ", ".join(missing)
    else:
        os.makedirs(os.path.dirname(STAMP), exist_ok=True)
        with open(STAMP, "w") as f:
            f.write(VERSION)
        text = u"Alles importiert. Warte unten rechts, bis die Shader fertig sind, und dr\u00fccke dann Play."
        if problems:
            text += u"\n\n%d Hinweise stehen im Output Log unter 'Frontier-Import'." % len(problems)
    unreal.EditorDialog.show_message("Project Frontier", text, unreal.AppMsgType.OK)
