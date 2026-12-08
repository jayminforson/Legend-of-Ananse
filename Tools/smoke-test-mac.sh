#!/bin/sh
# Smoke test for a packaged Mac build:
#  1. Picture: launches the app, takes an in-game screenshot after a few seconds (Ananse.SmokeShot)
#     and fails if it is (nearly) black - no light, camera inside geometry, missing shaders.
#  2. Controls: launches it again and runs Ananse.InputSelfTest, which presses every mapped
#     keyboard, mouse and gamepad control through the real input path and fails if any
#     action doesn't fire.
#  3. Boss: launches it in Lvl_Act1_Tano and runs Ananse.OniniBotTest, which walks into Onini's lagoon
#     with the left stick and fights him with pad buttons only, and fails unless Onini attacks,
#     takes hits, moves through all three phases and ends tied to the palm branch.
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

"$APP/Contents/MacOS/Ananse" $MAP -windowed -resx=1280 -resy=720 -nosplash -nosave \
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

# ---- 2. Controls
LOGDIR="$HOME/Library/Containers/com.YourCompany.Ananse/Data/Library/Logs/Ananse"
[ -d "$LOGDIR" ] || LOGDIR="$HOME/Library/Logs/Ananse"
rm -f "$LOGDIR/smoke-input.log"
"$APP/Contents/MacOS/Ananse" $MAP -windowed -resx=1280 -resy=720 -nosplash -nosave \
	-ExecCmds="Ananse.PauseAI,Ananse.InputSelfTest quit" -log=smoke-input.log >/dev/null 2>&1 &
PID=$!
( sleep 180; kill $PID 2>/dev/null ) &
WATCHDOG=$!
wait $PID || true
kill $WATCHDOG 2>/dev/null || true

RESULT=$(grep -h "INPUTTEST DONE" "$LOGDIR/smoke-input.log" 2>/dev/null | tail -1)
grep -h "INPUTTEST FAIL" "$LOGDIR/smoke-input.log" 2>/dev/null | sed 's/.*INPUTTEST/INPUTTEST/' >&2 || true
echo "Input test: ${RESULT#*INPUTTEST DONE: }"
case "$RESULT" in
	*", 0 failed"*) echo "INPUT TEST PASSED" ;;
	*) echo "INPUT TEST FAILED: some controls did not reach their actions (see $LOGDIR/smoke-input.log)" >&2; exit 1 ;;
esac

# ---- 3. Onini, with pad input only
rm -f "$LOGDIR/smoke-onini.log"
"$APP/Contents/MacOS/Ananse" /Game/Ananse/Maps/Lvl_Act1_Tano -windowed -resx=1280 -resy=720 -nosplash -nosave \
	-ExecCmds="Ananse.OniniBotTest quit" -log=smoke-onini.log >/dev/null 2>&1 &
PID=$!
( sleep 420; kill $PID 2>/dev/null ) &
WATCHDOG=$!
wait $PID || true
kill $WATCHDOG 2>/dev/null || true

RESULT=$(grep -h "ONINIBOT DONE" "$LOGDIR/smoke-onini.log" 2>/dev/null | tail -1)
grep -h "ONINIBOT FAIL" "$LOGDIR/smoke-onini.log" 2>/dev/null | sed 's/.*ONINIBOT/ONINIBOT/' >&2 || true
echo "Onini bot: ${RESULT#*ONINIBOT DONE: }"
case "$RESULT" in
	*", 0 failed"*) echo "ONINI BOT PASSED" ;;
	*) echo "ONINI BOT FAILED: see $LOGDIR/smoke-onini.log" >&2; exit 1 ;;
esac
