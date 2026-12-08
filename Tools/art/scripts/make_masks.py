# Cut the figure out of each concept front view (rembg, u2net) -> refs/front/<Name>_mask.png
import sys, os, glob
from rembg import remove, new_session
from PIL import Image
D = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/refs/front")
s = new_session("u2net")
names = sys.argv[1:] or [os.path.basename(f)[:-4] for f in glob.glob(D + "/*.jpg")]
for n in names:
    im = Image.open(os.path.join(D, n + ".jpg")).convert("RGB")
    m = remove(im, session=s, only_mask=True)
    m.save(os.path.join(D, n + "_mask.png")); print("MASK", n, m.getbbox())
