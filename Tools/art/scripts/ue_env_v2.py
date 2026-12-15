# Unreal 5.7 editor Python: import the v2 environment kits and (read-only) dump the persistent maps' layout.
# Steps come from scripts/ue_env_steps.txt (one per line): import, dump, quit.
# Launch: UnrealEditor Ananse.uproject -ExecutePythonScript=<this file>
import os, json, hashlib, unreal

ROOT = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource")
EXP = os.path.join(ROOT, "export", "ENV2")
STEPS = [s.strip() for s in open(os.path.join(ROOT, "scripts", "ue_env_steps.txt")).read().split() if s.strip()]
BASE = "/Game/Environment/V2"
log = lambda m: unreal.log_warning("ENV2 " + str(m))
eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools(); mel = unreal.MaterialEditingLibrary


def tex_import(files):
    """Import unique texture files (deduped by content) -> {path: asset}."""
    seen = {}; out = {}; tasks = []; plan = []
    for f in sorted(files):
        h = hashlib.md5(open(f, "rb").read()).hexdigest()
        if h in seen:
            out[f] = seen[h]; continue
        name = os.path.splitext(os.path.basename(f))[0]
        dst = f"{BASE}/Textures/{name}"
        seen[h] = dst; out[f] = dst
        if eal.does_asset_exist(dst):
            continue
        t = unreal.AssetImportTask(); t.filename = f; t.destination_path = f"{BASE}/Textures"; t.destination_name = name
        t.automated = True; t.replace_existing = True; t.save = False
        tasks.append(t); plan.append((dst, name))
    at.import_asset_tasks(tasks)
    for dst, name in plan:
        tx = unreal.load_asset(dst)
        if not tx:
            log("tex fail " + dst); continue
        if name.endswith("_N"):
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tx.set_editor_property("srgb", False)
        elif name.endswith("_R"):
            tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tx.set_editor_property("srgb", False)
        tx.set_editor_property("max_texture_size", 2048)
        tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        eal.save_loaded_asset(tx)
    return {k: v for k, v in out.items()}


def expr(m, cls, x, y):
    return mel.create_material_expression(m, cls, x, y)


def master(name, masked=False):
    path = f"{BASE}/Materials/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset(name, f"{BASE}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if masked:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
    P = unreal.MaterialProperty
    # base colour: texture * tint, or flat colour
    bt = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, -300); bt.set_editor_property("parameter_name", "BaseTex")
    tint = expr(m, unreal.MaterialExpressionVectorParameter, -900, -100); tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = expr(m, unreal.MaterialExpressionMultiply, -600, -250)
    mel.connect_material_expressions(bt, "RGB", mul, "A"); mel.connect_material_expressions(tint, "", mul, "B")
    flat = expr(m, unreal.MaterialExpressionVectorParameter, -600, -50); flat.set_editor_property("parameter_name", "BaseColor"); flat.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    sw = expr(m, unreal.MaterialExpressionStaticSwitchParameter, -350, -200); sw.set_editor_property("parameter_name", "UseBaseTex"); sw.set_editor_property("default_value", True)
    mel.connect_material_expressions(mul, "", sw, "True"); mel.connect_material_expressions(flat, "", sw, "False")
    mel.connect_material_property(sw, "", P.MP_BASE_COLOR)
    # normal
    nt = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 150); nt.set_editor_property("parameter_name", "NormalTex")
    nt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    nt.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
    nflat = expr(m, unreal.MaterialExpressionConstant3Vector, -600, 300); nflat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 0))
    nsw = expr(m, unreal.MaterialExpressionStaticSwitchParameter, -350, 180); nsw.set_editor_property("parameter_name", "UseNormalTex")
    mel.connect_material_expressions(nt, "RGB", nsw, "True"); mel.connect_material_expressions(nflat, "", nsw, "False")
    mel.connect_material_property(nsw, "", P.MP_NORMAL)
    # roughness
    rt = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 450); rt.set_editor_property("parameter_name", "RoughTex")
    rt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    rt.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    rs = expr(m, unreal.MaterialExpressionScalarParameter, -600, 600); rs.set_editor_property("parameter_name", "Roughness"); rs.set_editor_property("default_value", 0.8)
    rsw = expr(m, unreal.MaterialExpressionStaticSwitchParameter, -350, 480); rsw.set_editor_property("parameter_name", "UseRoughTex")
    mel.connect_material_expressions(rt, "R", rsw, "True"); mel.connect_material_expressions(rs, "", rsw, "False")
    mel.connect_material_property(rsw, "", P.MP_ROUGHNESS)
    mt = expr(m, unreal.MaterialExpressionScalarParameter, -350, 700); mt.set_editor_property("parameter_name", "Metallic")
    mel.connect_material_property(mt, "", P.MP_METALLIC)
    em = expr(m, unreal.MaterialExpressionVectorParameter, -350, 820); em.set_editor_property("parameter_name", "Emissive"); em.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(em, "", P.MP_EMISSIVE_COLOR)
    if masked:
        mel.connect_material_property(bt, "A", P.MP_OPACITY_MASK)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m


def make_mis(man, texmap):
    mo, mm = master("M_ENV_V2_Master"), master("M_ENV_V2_Masked", masked=True)
    out = {}
    for name, e in man.items():
        mi_name = "MI_" + name[2:] if name.startswith("M_") else "MI_" + name
        path = f"{BASE}/Materials/{mi_name}"
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        mi = at.create_asset(mi_name, f"{BASE}/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, mm if e.get("masked") else mo)
        if "D" in e:
            mel.set_material_instance_texture_parameter_value(mi, "BaseTex", unreal.load_asset(texmap[e["D"]]))
            t = e.get("tint", [1, 1, 1])
            mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(t[0], t[1], t[2], 1))
        else:
            mel.set_material_instance_static_switch_parameter_value(mi, "UseBaseTex", False)
            b = e.get("base", [0.5, 0.5, 0.5])
            mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(b[0], b[1], b[2], 1))
        if "N" in e:
            mel.set_material_instance_static_switch_parameter_value(mi, "UseNormalTex", True)
            mel.set_material_instance_texture_parameter_value(mi, "NormalTex", unreal.load_asset(texmap[e["N"]]))
        if "R" in e:
            mel.set_material_instance_static_switch_parameter_value(mi, "UseRoughTex", True)
            mel.set_material_instance_texture_parameter_value(mi, "RoughTex", unreal.load_asset(texmap[e["R"]]))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, "Roughness", float(e.get("rough", 0.8)))
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", float(e.get("metal", 0.0)))
        if "emit" in e:
            c = e["emit"]; mel.set_material_instance_vector_parameter_value(mi, "Emissive", unreal.LinearColor(c[0], c[1], c[2], 1))
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi)
        out[name] = mi
    return out


def import_meshes(mis):
    tasks = []
    for folder in sorted(os.listdir(EXP)):
        d = os.path.join(EXP, folder)
        if not os.path.isdir(d):
            continue
        for f in sorted(os.listdir(d)):
            if not f.endswith(".fbx"):
                continue
            ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = False
            ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
            ui.import_materials = False; ui.import_textures = False; ui.import_animations = False
            sd = ui.static_mesh_import_data
            sd.set_editor_property("combine_meshes", True); sd.set_editor_property("auto_generate_collision", True)
            sd.set_editor_property("generate_lightmap_u_vs", False)
            try:
                sd.set_editor_property("build_nanite", False)
            except Exception:
                pass
            t = unreal.AssetImportTask(); t.filename = os.path.join(d, f); t.destination_path = f"{BASE}/{folder}"
            t.destination_name = f[:-4]; t.automated = True; t.replace_existing = True; t.save = False; t.options = ui
            tasks.append(t)
    at.import_asset_tasks(tasks)
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    n = 0
    for t in tasks:
        p = f"{t.destination_path}/{t.destination_name}"
        sm = unreal.load_asset(p)
        if not sm:
            log("mesh fail " + p); continue
        mats = sm.get_editor_property("static_materials")
        for i, sl in enumerate(mats):
            key = str(sl.material_slot_name)
            mi = mis.get(key) or mis.get(key.split(".")[0])
            if mi:
                sm.set_material(i, mi)
            else:
                log(f"no MI for slot {key} on {t.destination_name}")
        sm.set_editor_property("light_map_coordinate_index", 1)
        sm.set_editor_property("light_map_resolution", 128 if sm.get_bounds().box_extent.x > 400 else 64)
        opt = unreal.EditorScriptingMeshReductionOptions()
        opt.set_editor_property("auto_compute_lod_screen_size", False)
        opt.set_editor_property("reduction_settings", [
            unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
            unreal.EditorScriptingMeshReductionSettings(0.5, 0.35),
            unreal.EditorScriptingMeshReductionSettings(0.2, 0.12)])
        try:
            sme.set_lods_with_notification(sm, opt, False)
        except Exception as e:
            log(f"lod fail {t.destination_name}: {e}")
        eal.save_loaded_asset(sm)
        n += 1
        log(f"mesh {t.destination_name} tris={sm.get_num_triangles(0)} lods={sm.get_num_lods()} r={sm.get_bounds().sphere_radius:.0f}")
    return n


if "import" in STEPS:
    man = json.load(open(os.path.join(EXP, "materials.json")))
    files = set()
    for e in man.values():
        for k in ("D", "N", "R"):
            if k in e:
                files.add(e[k])
    texmap = tex_import(files)
    log(f"textures {len(set(texmap.values()))}")
    mis = make_mis(man, texmap)
    log(f"materials {len(mis)}")
    log(f"meshes {import_meshes(mis)}")
    eal.save_directory(BASE, only_if_is_dirty=True, recursive=True)

if "dump" in STEPS:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    os.makedirs(os.path.join(ROOT, "ue_dump"), exist_ok=True)
    for mp in [l.strip() for l in open(os.path.join(ROOT, "scripts", "ue_env_maps.txt")).read().split() if l.strip()]:
        if not eal.does_asset_exist(mp):
            log("no map " + mp); continue
        unreal.EditorLoadingAndSavingUtils.load_map(mp)
        rows = []
        for a in eas.get_all_level_actors():
            try:
                o, ext = a.get_actor_bounds(False)
            except Exception:
                o, ext = a.get_actor_location(), unreal.Vector(0, 0, 0)
            r = {"label": a.get_actor_label(), "class": a.get_class().get_name(), "loc": [round(v, 1) for v in (a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z)],
                 "rot": [round(v, 1) for v in (a.get_actor_rotation().pitch, a.get_actor_rotation().yaw, a.get_actor_rotation().roll)],
                 "bo": [round(v, 1) for v in (o.x, o.y, o.z)], "bx": [round(v, 1) for v in (ext.x, ext.y, ext.z)],
                 "tags": [str(t) for t in a.tags], "folder": str(a.get_folder_path())}
            if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh:
                r["mesh"] = a.static_mesh_component.static_mesh.get_path_name()
            rows.append(r)
        json.dump(rows, open(os.path.join(ROOT, "ue_dump", mp.split("/")[-1] + ".json"), "w"), indent=0)
        log(f"dumped {mp} {len(rows)} actors")
    les.new_level("/Temp/Empty_Dump")   # leave the persistent maps untouched

log("DONE")
import builtins
if "quit" in STEPS and not getattr(builtins, "ANANSE_CHAIN", False):
    unreal.SystemLibrary.quit_editor()
