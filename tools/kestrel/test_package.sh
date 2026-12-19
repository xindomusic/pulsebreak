#!/bin/zsh
# Exercise both menu routes without writing scores or player settings.
set -euo pipefail
cd "${0:A:h:h:h}"
app="$PWD/build/visor-release/Mac/PulsebreakUE.app"
bin="$app/Contents/MacOS/PulsebreakUE"
dir="$PWD/build/visor/packaged"
shots="$HOME/Library/Containers/com.YourCompany.PulsebreakUE/Data/tmp/visor-$$"
mkdir -p "$dir"
codesign --verify --deep --strict "$app"
"$bin" -windowed -ResX=1120 -ResY=700 -PulsebreakAuto -SkyReview -KestrelReview -PulsebreakShotDir="$shots" > "$dir/game.log" 2>&1
cp "$shots"/portrait.png "$shots"/s??.png "$shots"/mix.wav "$dir/"
python3 tools/kestrel/check.py "$dir"
grep -F "SKY_FX loaded=25" "$dir/game.log"
grep -F "SKY_SCORE loaded=3" "$dir/game.log"
"$bin" -windowed -ResX=1120 -ResY=700 -PulsebreakAuto -SkyPilot -nullrhi -nosound -benchmark -fps=60 > "$dir/pilot.log" 2>&1
grep -E "SKY_TEST sectors=4 relays=12 kills=[0-9]+ upgrades=4 banked=1" "$dir/pilot.log"
"$bin" -windowed -ResX=1120 -ResY=700 -PulsebreakAuto -PulsebreakQuick -PulsebreakShotDir="$shots/classic" > "$dir/classic.log" 2>&1
cp "$shots/classic/03_combat_early.png" "$dir/classic.png"
grep -F "PULSE_SHOT 03_combat_early" "$dir/classic.log"
mkdir -p "$dir/visor"
"$bin" -windowed -ResX=1120 -ResY=700 -PulsebreakAuto -SkyReview -VisorReview -PulsebreakShotDir="$shots/visor" > "$dir/visor/game.log" 2>&1
cp "$shots"/visor/*.png "$dir/visor/"
python3 tools/visor/check.py "$dir/visor"
