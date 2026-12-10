# Imports Tools/art/ui/*.png (made by build_ui.py) into /Game/Ananse/UI/Textures as UI textures.
# Run headless from the repo root:
#   "<UE_5.7>/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Ananse.uproject" \
#       -run=pythonscript -script="$PWD/Tools/art/scripts/import_ui.py" -unattended -nullrhi
import glob
import os

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SRC = os.path.join(ROOT, "Tools", "art", "ui")
DEST = "/Game/Ananse/UI/Textures"

CONTENT = os.path.join(ROOT, "Content", "Ananse", "UI", "Textures")


def wanted(path):
    """New textures, and ones whose asset isn't locked read-only (unlock with git lfs to re-import those)"""
    asset = os.path.join(CONTENT, os.path.splitext(os.path.basename(path))[0] + ".uasset")
    return not os.path.exists(asset) or os.access(asset, os.W_OK)


PNGS = [p for p in sorted(glob.glob(os.path.join(SRC, "T_UI_*.png"))) if wanted(p)]
tasks = []
for path in PNGS:
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = DEST
    t.replace_existing = True
    t.automated = True
    t.factory = unreal.TextureFactory()   # the classic importer (Interchange needs Slate, which -nullrhi has not)
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for path in PNGS:
    obj_path = DEST + "/" + os.path.splitext(os.path.basename(path))[0]
    if True:
        tex = unreal.load_asset(obj_path)
        if not isinstance(tex, unreal.Texture2D):
            continue
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("never_stream", True)
        tex.set_editor_property("srgb", True)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        unreal.log("ANANSEUI imported %s" % obj_path)
