#!/bin/zsh
# The game's accelerated QA route uses time skips and scripted boss damage.
# It leaves personal records alone and closes automatically at the results.
set -eu
cd "${0:A:h}"
game="$PWD/build/motion20-release/Mac/PulsebreakUE.app/Contents/MacOS/PulsebreakUE"
if [[ ! -x "$game" ]]; then
    echo 'Build the Unreal game first with zsh tools/motion20/package.sh'
    exit 1
fi
exec "$game" -windowed -ResX=1440 -ResY=900 -PulsebreakAuto
