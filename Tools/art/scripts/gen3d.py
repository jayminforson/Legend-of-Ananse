# Image -> textured 3D via Tencent's free Hunyuan3D-2.1 Space (approved by Jaymin, option A).
# Usage: venv/bin/python -I gen3d.py <Name> [seed]
import sys, os, shutil, json, time
from gradio_client import Client, handle_file
name = sys.argv[1]; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1234
base = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource")
img = os.path.join(base, "refs", "front", name + ".jpg")
out = os.path.join(base, "gen", name); os.makedirs(out, exist_ok=True)
c = Client("tencent/Hunyuan3D-2.1")
t = time.time()
res = c.predict(image=handle_file(img), mv_image_front=None, mv_image_back=None, mv_image_left=None, mv_image_right=None,
                steps=int(os.environ.get("STEPS", 30)), guidance_scale=5.0, seed=seed, octree_resolution=256, check_box_rembg=True, num_chunks=8000,
                randomize_seed=False, api_name=os.environ.get("API", "/generation_all"))
print("RESULT", res, "secs", int(time.time() - t))
for i, f in enumerate(res[:2]):
    if isinstance(f, dict):
        f = f.get("value") or f.get("path")
    if isinstance(f, str) and os.path.exists(f):
        dst = os.path.join(out, f"{name}_{'shape' if i == 0 else 'textured'}{os.path.splitext(f)[1]}")
        shutil.copy(f, dst); print("SAVED", dst)
json.dump([r for r in res if isinstance(r, dict)], open(os.path.join(out, "stats.json"), "w"), default=str)
