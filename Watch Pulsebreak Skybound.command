#!/bin/zsh
# The game's pilot flies four sectors using normal inputs and banks the run.
# It leaves personal records alone and closes automatically at the results.
set -eu
cd "${0:A:h}"
game="$PWD/build/visor-release/Mac/PulsebreakUE.app/Contents/MacOS/PulsebreakUE"
if [[ ! -x "$game" ]]; then
    echo 'Build the Unreal game first with zsh tools/kestrel/package.sh'
    exit 1
fi
exec "$game" -windowed -ResX=1440 -ResY=900 -PulsebreakAuto -SkyPilot
