# Kaggle GPU job: Hunyuan3D-2 image -> shape -> full texture for Jaymin's creature concept art.
# Outputs /kaggle/working/<Name>.glb (textured) and <Name>_shape.glb.
import os, subprocess, sys, glob, time, gc, traceback

def sh(cmd):
    print(">>", cmd, flush=True)
    r = subprocess.run(cmd, shell=True)
    if r.returncode:
        print("!! exit", r.returncode, flush=True)
    return r.returncode

t0 = time.time()
os.chdir("/kaggle/working")
sh("nvidia-smi --query-gpu=name,memory.total --format=csv")
if not os.path.isdir("Hunyuan3D-2"):
    sh("git clone --depth 1 https://github.com/Tencent/Hunyuan3D-2.git")
os.chdir("Hunyuan3D-2")
sh("pip install -q -r requirements.txt")
sh("pip install -q -e .")
sh("pip install -q 'transformers==4.48.3' 'diffusers==0.32.2'")
sh("cd hy3dgen/texgen/custom_rasterizer && pip install -q --no-build-isolation .")
sh("cd hy3dgen/texgen/differentiable_renderer && python setup.py install > /dev/null 2>&1 || bash compile_mesh_painter.sh")
sys.path.insert(0, os.getcwd())
print("setup secs", int(time.time() - t0), flush=True)

import atexit, shutil
atexit.register(lambda: shutil.rmtree("/kaggle/working/Hunyuan3D-2", ignore_errors=True))
import torch
from PIL import Image
from hy3dgen.rembg import BackgroundRemover
from hy3dgen.shapegen import Hunyuan3DDiTFlowMatchingPipeline, FaceReducer, FloaterRemover, DegenerateFaceRemover

refs = sorted(glob.glob("/kaggle/input/**/*.jpg", recursive=True))
byname = {os.path.splitext(os.path.basename(f))[0]: f for f in refs}
print("refs", list(byname), flush=True)
rem = BackgroundRemover()
def cut(f):
    return rem(Image.open(f).convert("RGBA"))
shapes = {}
def clean(mesh, n):
    mesh = FloaterRemover()(mesh); mesh = DegenerateFaceRemover()(mesh); return FaceReducer()(mesh, max_facenum=n)
mv = Hunyuan3DDiTFlowMatchingPipeline.from_pretrained("tencent/Hunyuan3D-2mv", subfolder="hunyuan3d-dit-v2-mv")
ONLY = ("Onini",)
for k in [k for k in byname if k.endswith("_front") and k[:-6] in ONLY]:
    name = k[:-6]
    try:
        views = {"front": cut(byname[k])}
        if name + "_back" in byname: views["back"] = cut(byname[name + "_back"])
        views["front"].save(f"/kaggle/working/{name}_cutout.png")
        mesh = mv(image=views, num_inference_steps=50, octree_resolution=380, num_chunks=20000, generator=torch.manual_seed(12345))[0]
        mesh = clean(mesh, 90000); mesh.export(f"/kaggle/working/{name}_shape.glb")
        shapes[name] = (mesh, views["front"])
        print("SHAPE", name, len(mesh.faces), int(time.time() - t0), flush=True)
    except Exception:
        traceback.print_exc()
del mv; gc.collect(); torch.cuda.empty_cache()
shape_pipe = Hunyuan3DDiTFlowMatchingPipeline.from_pretrained("tencent/Hunyuan3D-2")
for k in [k for k in byname if "_prop" in k and k.split("_")[0] in ONLY]:
    try:
        img = cut(byname[k])
        mesh = shape_pipe(image=img, num_inference_steps=50, octree_resolution=380, num_chunks=20000, generator=torch.manual_seed(12345))[0]
        mesh = clean(mesh, 20000); shapes[k] = (mesh, img)
        mesh.export(f"/kaggle/working/{k}_shape.glb"); img.save(f"/kaggle/working/{k}_cutout.png")
        print("SHAPE", k, len(mesh.faces), int(time.time() - t0), flush=True)
    except Exception:
        traceback.print_exc()
del shape_pipe; gc.collect(); torch.cuda.empty_cache()
os.chdir("/kaggle/working")
sh("rm -rf Hunyuan3D-2")
print("DONE secs", int(time.time() - t0), flush=True)
