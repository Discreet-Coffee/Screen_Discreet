#!/bin/bash
# Builds the touchscreen firmware with Waveshare's esp32-XIP 3.1.1 board package and only the
# screen's libraries (an empty Arduino user folder, so nothing else is picked up).
# Expects the workspace layout in BUILDING.md: this repo in <workspace>/GIT/Screen_Discreet and
# the libraries in <workspace>/libraries/screen_libraries. Writes nothing into the repo:
# the build goes to <workspace>/tools/screen_build/sb (Screen_Discreet.ino.bin), the log to
# <workspace>/tools/screen_build/logs/screen_<label>.log.
# The compiler only sees drive letters (V: the workspace, U: the folder the IDE keeps Arduino15 in), so no
# personal folder name ends up in the .bin. They disappear on restart; the script makes them again.
# Run from Git Bash, in the repo:  bash tools/build_screen.sh <label> [clean]   (clean before flashing)
LABEL="${1:?give a label, for example v1412}"; CLEAN="${2:-}"
REPO="$(cd "$(dirname "$0")/.." && pwd)"; SK=Screen_Discreet
WS="$(cd "$REPO/../.." && pwd)"; TB="$WS/tools/screen_build"; LOG="$TB/logs/screen_$LABEL.log"
CLI="/c/Users/$USERNAME/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
mkdir -p "$TB/logs" "$TB/empty_user"
# builders get LVGL's settings from this repository, so this PC must build with the same file
cmp -s "$REPO/lvgl_settings/lv_conf.h" "$WS/libraries/screen_libraries/lv_conf.h" || { echo "STOPPED: libraries/screen_libraries/lv_conf.h is not the same as lvgl_settings/lv_conf.h. Copy it there first."; exit 1; }
[ -d /v/GIT/Screen_Discreet ] || powershell -NoProfile -Command "subst V: '$(cygpath -w "$WS")'"
[ -d /u/Arduino15 ] || powershell -NoProfile -Command "subst U: '$(cygpath -w "$LOCALAPPDATA")'"
ARD=U:/Arduino15                                 # the IDE's board packages, where esp32-XIP 3.1.1 is installed
TBW=V:/tools/screen_build
printf 'directories:\n  data: %s\n  downloads: %s/staging\n  user: %s/empty_user\n' "$ARD" "$ARD" "$TBW" > "$TB/screen-cli.yaml"
C=""; [ "$CLEAN" = clean ] && C="--clean"
"$CLI" --config-file "$TBW/screen-cli.yaml" compile $C --warnings all \
  --fqbn "esp32-XIP-3.1.1:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc,FlashMode=qio" \
  --libraries V:/libraries/screen_libraries --build-path "$TBW/sb" "V:/GIT/Screen_Discreet/$SK" > "$LOG" 2>&1; RC=$?
SK_W=$(grep -E "warning:" "$LOG" | grep -iE "screen_discreet[^\\/]*\.(cpp|h|ino|c):" | sort -u | wc -l)
echo "screen $LABEL: exit=$RC sketch_warnings=$SK_W"
grep -E "^Sketch uses|^Global variables" "$LOG"
[ $RC -ne 0 ] && grep -E "error" "$LOG" | head -20
if [ $RC -eq 0 ] && grep -aq "Users" "$TB/sb/$SK.ino.bin"; then echo "WARNING: a personal folder path is inside the .bin file"; RC=1; fi
exit $RC
