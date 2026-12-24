#!/bin/bash
# All the touchscreen's tests, on a PC (Linux or WSL). See tests/README.md.
#   LVGL=/path/to/lvgl bash tests/run_all.sh [scene ...]
# SCREEN_UI=folder tests another copy of the drawing code (V1.4.16 or older: EXTRA=-DOLD_SCREEN too).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/.." && pwd)"
LVGL="${LVGL:-$REPO/../../libraries/screen_libraries/lvgl}"
UI="${SCREEN_UI:-$REPO/Screen_Discreet}"
CONF="${CONF:-$REPO/lvgl_settings}"          # the folder with lv_conf.h
CACHE="${CACHE:-$HOME/.cache/discreet_screen_tests}"
EXTRA="${EXTRA:-}"
[ -f "$LVGL/lvgl.h" ] || { echo "LVGL 8.4.0 not found: set LVGL=/path/to/lvgl"; exit 2; }
LVGL="$(cd "$LVGL" && pwd)"
export LVGL

# build <name> <compiler flags> <linker flags>: the program ends up in $CACHE/<name>/preview
build() {
  local dir="$CACHE/$1" flags="-I$HERE/stubs -I$HERE -I$LVGL -I$CONF -I$UI -DARDUINO=10819 -DLV_CONF_INCLUDE_SIMPLE -w $2 $EXTRA" link="$3"
  mkdir -p "$dir/lv"
  # the graphics library takes the longest, so it is kept until its settings or the flags change
  local mark; mark="$(cat "$CONF/lv_conf.h" "$HERE/stubs/lv_conf.h" "$HERE/stubs/Arduino.h" "$LVGL/lvgl.h" | cksum) $flags"
  if [ ! -f "$dir/liblvgl.a" ] || [ "$(cat "$dir/mark" 2>/dev/null)" != "$mark" ]; then
    rm -f "$dir/liblvgl.a" "$dir"/lv/*.o
    (cd "$LVGL" && find src -name '*.c' | FLAGS="$flags" DIR="$dir" xargs -P "$(nproc)" -I{} bash -c 'gcc $FLAGS -c "$LVGL/{}" -o "$DIR/lv/$(echo "{}" | tr / _ | sed "s/\.c$/.o/")"') || return 1
    ar rcs "$dir/liblvgl.a" "$dir"/lv/*.o || return 1
    echo "$mark" > "$dir/mark"
  fi
  rm -f "$dir"/*.o "$dir/preview"
  gcc $flags -c "$UI/screen_discreet_logo.c" -o "$dir/logo.o" || return 1
  local f src pids=()
  for f in ui fake_net preview scenes; do
    src="$HERE/$f.cpp"; [ $f = ui ] && src="$UI/screen_discreet_ui.cpp"
    g++ -std=gnu++17 $flags -DSHOT_LOGS="\"$HERE/data\"" -c "$src" -o "$dir/$f.o" & pids+=($!)
  done
  for f in "${pids[@]}"; do wait "$f" || return 1; done
  g++ "$dir"/{ui,logo,fake_net,preview,scenes}.o "$dir/liblvgl.a" $link -lm -o "$dir/preview"
}

FAILED=0
# play <what it says> <program folder> [program options]
play() {
  local what="$1" dir="$CACHE/$2"; shift 2
  local out="$dir/pictures"; rm -rf "$out"; mkdir -p "$out"
  "$dir/preview" --out="$out" "$@" > "$dir/log.txt" 2>&1
  local rc=$?
  grep -E "PROBLEM|ERROR: AddressSanitizer|runtime error" "$dir/log.txt" | sort -u | head -40
  if [ $rc -eq 0 ] && ! grep -qE "ERROR: AddressSanitizer|runtime error" "$dir/log.txt"; then echo "PASS  $what: $(tail -1 "$dir/log.txt")"
  else FAILED=$((FAILED + 1)); echo "FAIL  $what: $(tail -1 "$dir/log.txt")"; fi
}
# keep <program folder> <where the pictures go>
keep() { python3 "$HERE/png.py" "$CACHE/$1/pictures"; mkdir -p "$2"; cp "$CACHE/$1"/pictures/*.png "$2"/ 2>/dev/null; }

build normal "-O1 -g" "" || { echo "FAIL  build"; exit 1; }
play "every page, light" normal "$@";        keep normal "$HERE/out"
play "every page, dark" normal --dark "$@";  keep normal "$HERE/out/dark"

if build checked "-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" "-fsanitize=address,undefined"; then
  export ASAN_OPTIONS=detect_leaks=0
  play "memory mistakes" checked "$@"
else FAILED=$((FAILED + 1)); echo "FAIL  build with the memory checker"; fi

# 32-bit, like the ESP32. Ubuntu: apt install g++-multilib. Or, with nothing installed: unpack its packages in ~/m32root
# (apt-get download lib32gcc-15-dev lib32stdc++-15-dev libc6-dev-i386, then dpkg-deb -x each; 15 = your g++)
M32="-m32"; L32="-m32 -static"; V="$(g++ -dumpversion | cut -d. -f1)"; R="$HOME/m32root"; G="$R/usr/lib/gcc/x86_64-linux-gnu/$V/32"
if ! echo '#include <string>' | g++ -m32 -xc++ -fsyntax-only - 2>/dev/null; then
  if [ -d "$G" ]; then
    M32="-m32 -isystem $R/usr/include/x86_64-linux-gnu/c++/$V/32 -isystem $R/usr/include -isystem $R/usr/include/x86_64-linux-gnu -idirafter /usr/include/x86_64-linux-gnu"
    L32="-m32 -static -B$R/usr/lib32 -B$G -L$R/usr/lib32 -L$G"
  else M32=""; fi
fi
if [ -z "$M32" ]; then
  echo "SKIP  graphics memory: this PC's g++ has no 32-bit parts (apt install g++-multilib)"
  [ -n "${CI:-}" ] && FAILED=$((FAILED + 1))
elif build memory "-O1 -DMEASURE $M32" "$L32"; then
  play "graphics memory" memory "$@"
  awk '/^  memory / { for (i = 2; i <= NF; i++) if ($i == "bytes" && $(i-1) + 0 > most) { most = $(i-1) + 0; line = $0 } } END { sub(/^  memory */, "      the most: ", line); print line }' "$CACHE/memory/log.txt"
else FAILED=$((FAILED + 1)); echo "FAIL  32-bit build"; fi

echo "== $((4 - FAILED)) of 4 passed, pictures in tests/out =="
[ $FAILED -eq 0 ]
