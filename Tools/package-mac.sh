#!/bin/sh
# Packages a Development Mac build: starts in the Prologue (Lvl_Prologue), which leads on to Act I (Lvl_Act1_Tano); the arena test map
# is included too (console: open Lvl_SilkArena_Test) and copies the app to
# ../Builds/Mac/Ananse.app (next to the repo, so it is never committed).
#
# Uses the staged app rather than BuildCookRun's -archive copy: on UE 5.7.4 the archive
# step drops Contents/UE (content paks and libtbb), giving an app that won't start.
#
# Usage: Tools/package-mac.sh [path-to-UE_5.7]   (default /Users/Shared/Epic Games/UE_5.7)
# Set ANANSE_OUT to copy the app somewhere else (e.g. ANANSE_OUT=../Builds/Mac-Act1).
set -e
ENGINE="${1:-/Users/Shared/Epic Games/UE_5.7}"
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT="${ANANSE_OUT:-$ROOT/../Builds/Mac}"
case "$OUT" in /*) ;; *) OUT="$ROOT/$OUT" ;; esac

"$ENGINE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
	-project="$ROOT/Ananse.uproject" -platform=Mac -clientconfig=Development \
	-build -cook -stage -pak -map=/Game/Ananse/Maps/Lvl_Prologue+/Game/Ananse/Maps/Lvl_Act1_Tano+/Game/Ananse/Maps/Lvl_SilkArena_Test \
	-nop4 -utf8output -unattended

mkdir -p "$OUT"
rm -rf "$OUT/Ananse.app"
ditto "$ROOT/Saved/StagedBuilds/Mac/Ananse.app" "$OUT/Ananse.app"
echo "Packaged: $OUT/Ananse.app ($(du -sh "$OUT/Ananse.app" | cut -f1))"

# Fail the packaging run if the game renders black
"$ROOT/Tools/smoke-test-mac.sh" "$OUT/Ananse.app"
