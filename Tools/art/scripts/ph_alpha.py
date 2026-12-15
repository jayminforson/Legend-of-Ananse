# For Poly Haven models with alpha-tested foliage: fetch the 2K Alpha maps and bake RGBA PNG diffuse maps next to the glTF.
import json, os, sys, urllib.request
from PIL import Image
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "polyhaven", "model")
UA = {"User-Agent": "ananse-art-pipeline"}
get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=120).read()
for mid in sorted(os.listdir(ROOT)):
    d = json.loads(get(f"https://api.polyhaven.com/files/{mid}"))
    keys = [k for k in d if "alpha" in k.lower()]
    for k in keys:
        url = d[k]["2k"]["png"]["url"]; fn = os.path.join(ROOT, mid, "textures", os.path.basename(url))
        if not os.path.exists(fn):
            open(fn, "wb").write(get(url))
        stem = os.path.basename(url).replace("_alpha_2k.png", "")      # e.g. shrub_01 or island_tree_01_leaves
        diff = os.path.join(ROOT, mid, "textures", stem + "_diff_2k.jpg")
        if os.path.exists(diff):
            rgb = Image.open(diff).convert("RGB"); a = Image.open(fn).convert("L").resize(rgb.size)
            rgb.putalpha(a); rgb.save(os.path.join(ROOT, mid, "textures", stem + "_diffa_2k.png"))
            print("RGBA", mid, stem, flush=True)
        else:
            print("no diff for", mid, stem, k, flush=True)
