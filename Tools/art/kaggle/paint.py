# Texture the shapes from the ananse-mv-3d kernel (its outputs are mounted as input). Relays GLBs through the log.
import os, subprocess, sys, glob, time, gc, traceback, base64, gzip
def sh(c):
    print(">>", c, flush=True); return subprocess.run(c, shell=True).returncode
t0 = time.time(); os.chdir("/kaggle/working")
sh("git clone --depth 1 https://github.com/Tencent/Hunyuan3D-2.git")
os.chdir("Hunyuan3D-2")
sh("pip install -q -r requirements.txt"); sh("pip install -q -e .")
sh("pip install -q 'transformers==4.48.3' 'diffusers==0.32.2'")
sh("cd hy3dgen/texgen/custom_rasterizer && pip install -q --no-build-isolation .")
sh("cd hy3dgen/texgen/differentiable_renderer && python setup.py install > /dev/null 2>&1 || bash compile_mesh_painter.sh")
sys.path.insert(0, os.getcwd())
import torch, trimesh
from PIL import Image
from hy3dgen.texgen import Hunyuan3DPaintPipeline
paint = Hunyuan3DPaintPipeline.from_pretrained("tencent/Hunyuan3D-2")
try: paint.enable_model_cpu_offload()
except Exception as e: print("no offload", e)
os.makedirs("/kaggle/working/out", exist_ok=True)
for f in sorted(glob.glob("/kaggle/input/**/*_shape.glb", recursive=True)):
    name = os.path.basename(f)[:-10]
    try:
        mesh = trimesh.load(f, force="mesh")
        cut = glob.glob(f"/kaggle/input/**/{name}_cutout.png", recursive=True)[0]
        tm = paint(mesh, image=Image.open(cut))
        tm.export(f"/kaggle/working/out/{name}.glb"); print("TEXTURED", name, int(time.time() - t0), flush=True)
    except Exception:
        traceback.print_exc()
    gc.collect(); torch.cuda.empty_cache()
os.chdir("/kaggle/working"); sh("rm -rf Hunyuan3D-2")
for f in sorted(glob.glob("/kaggle/working/out/*.glb")):
    s64 = base64.b64encode(gzip.compress(open(f, "rb").read())).decode()
    for i in range(0, len(s64), 60000):
        print(f"B64 {os.path.basename(f)} {i // 60000} {s64[i:i + 60000]}", flush=True)
print("DONE secs", int(time.time() - t0), flush=True)
