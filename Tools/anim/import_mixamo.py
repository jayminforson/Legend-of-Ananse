"""Import the Mixamo combat clips and retarget them onto SK_Mannequin (the cast's skeleton).

Run inside the editor (no UI needed):
  ANANSE_QUIT=1 UnrealEditor Ananse.uproject -ExecutePythonScript="$PWD/Tools/anim/import_mixamo.py" -unattended
(the FBX import needs Slate, so run it in the editor rather than the pythonscript commandlet)
with the FBXs from Docs/animation/mixamo_clips.md in ANANSE_MIXAMO_DIR
(default ~/Desktop/Legend of Ananse/ArtSource/mixamo).

Everything it makes lives under /Game/ThirdParty/Mixamo, which is gitignored: Mixamo's licence allows use
in the game, not redistribution of the raw clips. The game falls back to Manny's clips when they're missing.

  Raw/    Y Bot (from the first clip, which carries the skin) and every clip on the Y Bot skeleton
  Rigs/   IK_Mixamo (auto-generated), IK_MannyCast (auto-generated), RTG_Mixamo_to_Manny
  Manny/  the retargeted clips, named MX_<Clip>, on SK_Mannequin
"""
import os
import re
import unreal

SRC = os.environ.get("ANANSE_MIXAMO_DIR", os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/mixamo"))
ROOT = "/Game/ThirdParty/Mixamo"
RAW, RIGS, OUT = ROOT + "/Raw", ROOT + "/Rigs", ROOT + "/Manny"
SKIN_CLIP = "Standing Melee Attack Horizontal.fbx"
MANNY_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"

tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("MIXAMO " + msg)


def clip_name(fbx):
    words = re.sub(r"[^A-Za-z0-9 ]", " ", os.path.splitext(fbx)[0]).split()
    return "MX_" + "".join(w[:1].upper() + w[1:] for w in words)


def import_fbx(path, dest, name, skeleton=None):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_mesh", skeleton is None)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    if skeleton:
        ui.set_editor_property("skeleton", skeleton)
    ui.anim_sequence_import_data.set_editor_property("import_bone_tracks", True)
    ui.anim_sequence_import_data.set_editor_property("remove_redundant_keys", False)
    ui.anim_sequence_import_data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    tools.import_asset_tasks([task])
    return list(task.get_editor_property("imported_object_paths"))


def find(path_dir, cls):
    for p in lib.list_assets(path_dir, recursive=False):
        a = lib.load_asset(p)
        if isinstance(a, cls):
            yield a


def make(name, path, cls, factory):
    full = path + "/" + name
    if lib.does_asset_exist(full):
        lib.delete_asset(full)
    return tools.create_asset(name, path, cls, factory)


def main():
    if not os.path.isdir(SRC):
        log("no clip folder at " + SRC)
        return
    fbxs = sorted(f for f in os.listdir(SRC) if f.lower().endswith(".fbx"))
    log("%d FBX files in %s" % (len(fbxs), SRC))

    # Interchange drops skin-less FBX clips ("no data to import"); the classic FBX importer honours FbxImportUI's skeleton
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX false")

    # 1. Y Bot + its skeleton from the skinned clip, then every clip on that skeleton
    import_fbx(os.path.join(SRC, SKIN_CLIP), RAW, "YBot")
    ybot = next(find(RAW, unreal.SkeletalMesh), None)
    if not ybot:
        log("FAILED: Y Bot mesh not imported")
        return
    skel = ybot.get_editor_property("skeleton")
    for f in fbxs:
        import_fbx(os.path.join(SRC, f), RAW, clip_name(f), skel)
    raw = [a for a in find(RAW, unreal.AnimSequence)]
    # The skinned import's own clip (named after the mesh) duplicates the clip imported on its own; drop it, and drop
    # any importer suffix from the rest
    for a in raw:
        if a.get_name().startswith("YBot"):
            lib.delete_asset(a.get_path_name())
        elif "_Take_" in a.get_name():
            lib.delete_asset(a.get_path_name())  # the skinned file's empty extra take
        elif "_Anim" in a.get_name():
            lib.rename_asset(a.get_path_name(), RAW + "/" + a.get_name().split("_Anim")[0])
    raw = [a for a in find(RAW, unreal.AnimSequence)]
    log("%d raw clips on %s" % (len(raw), skel.get_name()))

    # 2. IK rigs: auto-generated retarget chains for both skeletons
    manny = unreal.load_asset(MANNY_MESH)
    rigs = {}
    for name, mesh in (("IK_Mixamo", ybot), ("IK_MannyCast", manny)):
        rig = make(name, RIGS, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
        c = unreal.IKRigController.get_controller(rig)
        c.set_skeletal_mesh(mesh)
        c.apply_auto_generated_retarget_definition()
        rigs[name] = rig
        log("%s: root %s" % (name, c.get_retarget_root()))

    # 3. Retargeter: Mixamo (T-pose) -> Manny (A-pose); the target is posed to match the source
    rtg = make("RTG_Mixamo_to_Manny", RIGS, unreal.IKRetargeter, unreal.IKRetargetFactory())
    r = unreal.IKRetargeterController.get_controller(rtg)
    r.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, rigs["IK_Mixamo"])
    r.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, rigs["IK_MannyCast"])
    r.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, ybot)
    r.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, manny)
    if r.get_num_retarget_ops() == 0:  # the factory already adds the default stack
        r.add_default_ops()
    r.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, rigs["IK_Mixamo"])
    r.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, rigs["IK_MannyCast"])
    r.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    r.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    log("retargeter ops: %d" % r.get_num_retarget_ops())
    lib.save_loaded_asset(rtg)

    # 3b. An in-place twin for moves whose hips travel (dodges, rolls, jump attacks, knockdowns): the game moves the
    # capsule itself, so the pelvis must not slide away from it horizontally
    rtg_ip = make("RTG_Mixamo_to_Manny_InPlace", RIGS, unreal.IKRetargeter, unreal.IKRetargetFactory())
    ri = unreal.IKRetargeterController.get_controller(rtg_ip)
    ri.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, rigs["IK_Mixamo"])
    ri.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, rigs["IK_MannyCast"])
    ri.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, ybot)
    ri.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, manny)
    if ri.get_num_retarget_ops() == 0:
        ri.add_default_ops()
    ri.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.SOURCE, rigs["IK_Mixamo"])
    ri.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, rigs["IK_MannyCast"])
    ri.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    ri.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    pinned = False
    for i in range(ri.get_num_retarget_ops()):
        oc = ri.get_op_controller(i)
        log("op %d %s %s" % (i, ri.get_op_name(i), type(oc).__name__ if oc else None))
        if oc and hasattr(oc, "get_settings"):
            st = oc.get_settings()
            if hasattr(st, "scale_horizontal") or "scale_horizontal" in dir(st):
                st.set_editor_property("scale_horizontal", 0.0)
                oc.set_settings(st)
                pinned = True
    log("in-place pelvis pinned: %s" % pinned)
    lib.save_loaded_asset(rtg_ip)

    # 4. Duplicate every raw clip onto SK_Mannequin
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    def retarget(assets, asset_rtg):
        datas = [reg.get_asset_by_object_path(a.get_path_name()) for a in assets]
        made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(datas, ybot, manny, asset_rtg, "", "", "", "_Manny", False, True)
        for d in made:
            a = d.get_asset()
            if isinstance(a, unreal.AnimSequence):
                dest = OUT + "/" + a.get_name().replace("_Manny", "").split("_Anim")[0]
                if lib.does_asset_exist(dest):
                    lib.delete_asset(dest)
                lib.rename_asset(a.get_path_name(), dest)
    travels = re.compile(r"Dodge|Roll|JumpAttack|KnockedDown|GettingUp|GreatSword")
    retarget([a for a in raw if not travels.search(a.get_name())], rtg)
    retarget([a for a in raw if travels.search(a.get_name())], rtg_ip)
    out = list(find(OUT, unreal.AnimSequence))
    for a in out:
        log("CLIP %s %.2fs" % (a.get_name(), a.get_play_length()))
    lib.save_directory(ROOT)
    log("DONE %d clips retargeted" % len(out))


try:
    main()
finally:
    if os.environ.get("ANANSE_QUIT"):
        unreal.SystemLibrary.quit_editor()
