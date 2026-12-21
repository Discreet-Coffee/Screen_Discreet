#!/bin/bash
# Builds the touchscreen firmware with Waveshare's esp32-XIP 3.1.1 board package and only the
# screen's libraries (an empty Arduino user folder, so nothing else is picked up).
# Expects the workspace layout in BUILDING.md: this repo in <workspace>/GIT/Screen_Discreet and
# the libraries in <workspace>/libraries/screen_libraries. Writes nothing into the repo:
# the build goes to <workspace>/tools/screen_build/sb (Screen_Discreet.ino.bin), the log to
# <workspace>/tools/screen_build/logs/screen_<label>.log.
# Run from Git Bash, in the repo:  bash tools/build_screen.sh <label> [clean]   (clean before flashing)
LABEL="${1:?give a label, for example v1412}"; CLEAN="${2:-}"
REPO="$(cd "$(dirname "$0")/.." && pwd)"; SK=Screen_Discreet
WS="$(cd "$REPO/../.." && pwd)"; TB="$WS/tools/screen_build"; LOG="$TB/logs/screen_$LABEL.log"
CLI="/c/Users/$USERNAME/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
ARD="$(cygpath -m "$LOCALAPPDATA/Arduino15")"   # the IDE's board packages, where esp32-XIP 3.1.1 is installed
mkdir -p "$TB/logs" "$TB/empty_user"
TBW="$(cygpath -m "$TB")"
printf 'directories:\n  data: %s\n  downloads: %s/staging\n  user: %s/empty_user\n' "$ARD" "$ARD" "$TBW" > "$TB/screen-cli.yaml"
C=""; [ "$CLEAN" = clean ] && C="--clean"
"$CLI" --config-file "$TBW/screen-cli.yaml" compile $C --warnings all \
  --fqbn "esp32-XIP-3.1.1:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc,FlashMode=qio" \
  --libraries "$(cygpath -w "$WS/libraries/screen_libraries")" --build-path "$TBW/sb" "$(cygpath -w "$REPO/$SK")" > "$LOG" 2>&1; RC=$?
SK_W=$(grep -E "warning:" "$LOG" | grep -iE "screen_discreet[^\\/]*\.(cpp|h|ino|c):" | sort -u | wc -l)
echo "screen $LABEL: exit=$RC sketch_warnings=$SK_W"
grep -E "^Sketch uses|^Global variables" "$LOG"
[ $RC -ne 0 ] && grep -E "error" "$LOG" | head -20
exit $RC
