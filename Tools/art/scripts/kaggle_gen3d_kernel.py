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
print("refs", refs, flush=True)
rem = BackgroundRemover()
shapes = {}
shape_pipe = Hunyuan3DDiTFlowMatchingPipeline.from_pretrained("tencent/Hunyuan3D-2")
for f in refs:
    name = os.path.splitext(os.path.basename(f))[0]
    try:
        img = Image.open(f).convert("RGBA")
        img = rem(img)
        img.save(f"/kaggle/working/{name}_cutout.png")
        mesh = shape_pipe(image=img, num_inference_steps=50, octree_resolution=380, num_chunks=20000,
                          generator=torch.manual_seed(12345))[0]
        mesh = FloaterRemover()(mesh); mesh = DegenerateFaceRemover()(mesh); mesh = FaceReducer()(mesh, max_facenum=60000)
        mesh.export(f"/kaggle/working/{name}_shape.glb")
        shapes[name] = (mesh, img)
        print("SHAPE", name, len(mesh.faces), int(time.time() - t0), flush=True)
    except Exception:
        traceback.print_exc()
del shape_pipe; gc.collect(); torch.cuda.empty_cache()

from hy3dgen.texgen import Hunyuan3DPaintPipeline
paint = Hunyuan3DPaintPipeline.from_pretrained("tencent/Hunyuan3D-2")
try:
    paint.enable_model_cpu_offload()
except Exception as e:
    print("no offload", e)
for name, (mesh, img) in shapes.items():
    try:
        tm = paint(mesh, image=img)
        tm.export(f"/kaggle/working/{name}.glb")
        print("TEXTURED", name, int(time.time() - t0), flush=True)
    except Exception:
        traceback.print_exc()
    gc.collect(); torch.cuda.empty_cache()
os.chdir("/kaggle/working")
sh("rm -rf Hunyuan3D-2")
print("DONE secs", int(time.time() - t0), flush=True)
