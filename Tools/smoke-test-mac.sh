#!/bin/sh
# Smoke test for a packaged Mac build: launches the app, takes an in-game screenshot after a few
# seconds (Ananse.SmokeShot), and fails if the picture is (nearly) black - e.g. the scene renders
# with no light, the camera is inside geometry, or shaders are missing.
#
# Usage: Tools/smoke-test-mac.sh [path/to/Ananse.app] [map]
# Writes the screenshot next to the app as smoke-test.png.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
APP="${1:-$ROOT/../Builds/Mac/Ananse.app}"
MAP="${2:-}"
SHOTS_SANDBOX="$HOME/Library/Containers/com.YourCompany.Ananse/Data/Library/Application Support/Epic/Ananse/Saved/Screenshots"
SHOTS_PLAIN="$HOME/Library/Application Support/Epic/Ananse/Saved/Screenshots"
MARK=$(mktemp)
sleep 1

"$APP/Contents/MacOS/Ananse" $MAP -windowed -resx=1280 -resy=720 -nosplash \
	-ExecCmds="Ananse.PauseAI,Ananse.SmokeShot 6" -log=smoke-test.log >/dev/null 2>&1 &
PID=$!
# Give up after 3 minutes
( sleep 180; kill $PID 2>/dev/null ) &
WATCHDOG=$!
wait $PID || true
kill $WATCHDOG 2>/dev/null || true

SHOT=$(find "$SHOTS_SANDBOX" "$SHOTS_PLAIN" -name "*.png" -newer "$MARK" 2>/dev/null | head -1)
rm -f "$MARK"
if [ -z "$SHOT" ]; then
	echo "SMOKE TEST FAILED: no screenshot was taken (did the app start?)" >&2
	exit 1
fi
cp "$SHOT" "$(dirname "$APP")/smoke-test.png"

BMP=$(mktemp).bmp
sips -s format bmp "$SHOT" --out "$BMP" >/dev/null
python3 -I - "$BMP" <<'PY'
import struct, sys
data = open(sys.argv[1], "rb").read()
offset = struct.unpack_from("<I", data, 10)[0]
width, height = struct.unpack_from("<ii", data, 18)
bpp = struct.unpack_from("<H", data, 28)[0] // 8
height = abs(height)
row = (width * bpp + 3) & ~3
total = lit = 0
count = 0
for y in range(0, height, 4):
    base = offset + y * row
    for x in range(0, width, 4):
        b, g, r = data[base + x * bpp: base + x * bpp + 3]
        v = (r + g + b) / 3
        total += v
        lit += v > 30
        count += 1
mean = total / count
lit_share = lit / count
print("Smoke test: mean brightness %.1f / 255, %.0f%% of pixels lit" % (mean, lit_share * 100))
if mean < 20 or lit_share < 0.25:
    print("SMOKE TEST FAILED: the game renders (nearly) black", file=sys.stderr)
    sys.exit(1)
print("SMOKE TEST PASSED")
PY
