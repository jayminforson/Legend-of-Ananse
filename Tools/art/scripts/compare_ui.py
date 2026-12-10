# Side-by-side pictures: each panel of Jaymin's reference mockups (Docs/art-direction/ref_*.jpg) next to
# the same screen in the game (Ananse.UIShots screenshots).
#   python3 Tools/art/scripts/compare_ui.py <start> <pause> <skill-web> <inventory> <hud>   (screenshot PNGs)
# -> Docs/art-direction/screenshots/compare_*.jpg
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
ART = os.path.join(ROOT, "Docs", "art-direction")
FONT = os.path.join(ROOT, "Content", "Ananse", "UI", "Fonts", "AlegreyaSans-Bold.ttf")
# panel boxes in the reference images (pixels of the originals)
PANELS = {
    "start": ("ref_menus.jpg", (76, 84, 1274, 774)),
    "pause": ("ref_menus.jpg", (1355, 84, 2554, 774)),
    "skill-web": ("ref_menus.jpg", (76, 859, 1274, 1553)),
    "inventory": ("ref_menus.jpg", (1355, 859, 2554, 1553)),
    "hud": ("ref_hud_vitals.jpg", (1442, 702, 2532, 1507)),
}


def side_by_side(name, shot):
    ref_file, box = PANELS[name]
    ref = Image.open(os.path.join(ART, ref_file)).convert("RGB").crop(box)
    game = Image.open(shot).convert("RGB")
    H = 540
    ref = ref.resize((int(ref.width * H / ref.height), H), Image.LANCZOS)
    game = game.resize((int(game.width * H / game.height), H), Image.LANCZOS)
    out = Image.new("RGB", (ref.width + game.width + 30, H + 50), (24, 18, 14))
    out.paste(ref, (10, 40))
    out.paste(game, (ref.width + 20, 40))
    d = ImageDraw.Draw(out)
    f = ImageFont.truetype(FONT, 24)
    d.text((14, 8), "Reference", font=f, fill=(230, 200, 140))
    d.text((ref.width + 24, 8), "In the game", font=f, fill=(230, 200, 140))
    path = os.path.join(ART, "screenshots", "compare_%s.jpg" % name)
    out.save(path, quality=88)
    print("wrote", path)


if __name__ == "__main__":
    for name, shot in zip(("start", "pause", "skill-web", "inventory", "hud"), sys.argv[1:]):
        side_by_side(name, shot)
