#!/bin/sh
# Boot the disk in FS-UAE without a screen and look at what it shows.
#   smoke_test.sh build/boomer.adf [directory for the screenshots]
# The title must appear, fire must lead to the story and then into the first
# level, and walking must change the view.  Needs fs-uae, xvfb, xdotool,
# x11-apps and imagemagick; FS-UAE boots with its built-in ROM replacement.
set -eu
ADF=$(realpath "$1")
OUT=${2:-$(dirname "$ADF")/smoke}
mkdir -p "$OUT/home"
OUT=$(realpath "$OUT")
HERE=$(cd "$(dirname "$0")" && pwd)
export HOME="$OUT/home"

cat > "$OUT/run.sh" <<EOS
fs-uae --amiga_model=A500 --floppy_drive_0="$ADF" --fullscreen=0 \
  --window_width=752 --window_height=572 --automatic_input_grab=0 \
  --floppy_drive_speed=800 --video_sync=0 --stdout=1 > "$OUT/fsuae.log" 2>&1 &
shot() { xwd -root -silent | convert xwd:- "$OUT/\$1.png"; }
key() { xdotool keydown \$1; sleep \$2; xdotool keyup \$1; sleep 0.3; }
sleep \${BOOT_WAIT:-25}
shot 1-title
key space 0.3; sleep 1
shot 2-story
key space 0.3; sleep 2
shot 3-level
key Up 1.5
key Right 0.6
shot 4-moved
key space 0.3
shot 5-fired
pkill fs-uae || true
EOS
xvfb-run -a -s "-screen 0 800x600x24" sh "$OUT/run.sh"
python3 "$HERE/check_shots.py" "$OUT"
