# Unreal 5.7 Python: export the template's SKM_Manny_Simple (on SK_Mannequin) to FBX for skinning in Blender.
import os
import unreal

OUT = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/ue")
os.makedirs(OUT, exist_ok=True)
mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
task = unreal.AssetExportTask()
task.object = mesh
task.filename = os.path.join(OUT, "SKM_Manny_Simple.fbx")
task.automated = True
task.replace_identical = True
task.prompt = False
opts = unreal.FbxExportOption()
opts.ascii = False
opts.export_morph_targets = False
opts.level_of_detail = False
opts.collision = False
task.options = opts
ok = unreal.Exporter.run_asset_export_task(task)
unreal.log(f"MANNY_EXPORT ok={ok} -> {task.filename}")
