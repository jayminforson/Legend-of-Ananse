# Download CC0 Poly Haven assets at 2K: textures (diffuse, GL normal, roughness, AO, displacement) and models (glTF).
# Usage: python ph_fetch.py tex|model <id> [<id> ...]   -> ArtSource/polyhaven/<kind>/<id>/
import json, os, sys, urllib.request, time
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "polyhaven")
UA = {"User-Agent": "ananse-art-pipeline"}
def get(url):
    for i in range(4):
        try:
            return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120).read()
        except Exception as e:
            time.sleep(2 * (i + 1)); err = e
    raise err
def save(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 0: return
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path, "wb").write(get(url))
kind, ids = sys.argv[1], sys.argv[2:]
for aid in ids:
    try:
        f = json.loads(get(f"https://api.polyhaven.com/files/{aid}"))
        d = os.path.join(ROOT, kind, aid)
        if kind == "tex":
            for m, key in (("Diffuse", "diff"), ("nor_gl", "nor_gl"), ("Rough", "rough"), ("AO", "ao"), ("Displacement", "disp")):
                if m in f and "2k" in f[m]:
                    e = f[m]["2k"].get("png") or f[m]["2k"].get("jpg")
                    save(e["url"], os.path.join(d, f"{aid}_{key}_2k.png"))
        else:
            g = f["gltf"]["2k"]["gltf"]; save(g["url"], os.path.join(d, os.path.basename(g["url"])))
            for rel, e in g.get("include", {}).items(): save(e["url"], os.path.join(d, rel))
        print("GOT", kind, aid, flush=True)
    except Exception as e:
        print("FAIL", kind, aid, e, flush=True)
